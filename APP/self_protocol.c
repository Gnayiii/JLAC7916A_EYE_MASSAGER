#include "self_protocol.h"
#include "string.h"

/*
 * 计算CRC-16/MODBUS。
 * 每个输入字节与CRC低8位异或，再按最低位逐位处理8次。
 */
u16 self_protocol_crc16(const u8 *data, u16 len)
{
    u16 crc = 0xFFFF;
    u16 i;
    u8 bit;

    /* len为0时允许data为NULL，计算结果为CRC初值。 */
    if (data == NULL && len != 0)
    {
        return 0;
    }

    for (i = 0; i < len; i++)
    {
        crc ^= data[i];

        for (bit = 0; bit < 8; bit++)
        {
            if (crc & 0x0001)
            {
                crc = (crc >> 1) ^ 0xA001;
            }
            else
            {
                crc >>= 1;
            }
        }
    }

    return crc;
}

/* 初始化缓存。SPP和BLE连接建立前应分别调用一次。 */
void self_protocol_init(self_protocol_ctx_t *ctx)
{
    if (ctx == NULL)
    {
        return;
    }

    memset(ctx, 0, sizeof(*ctx));
}

/*
 * 组装发送帧：
 * AA 55 + CMD + LEN + DATA + CRC_L + CRC_H。
 */
u16 self_protocol_encode(u8 command,
                         const u8 *data,
                         u8 data_len,
                         u8 *output,
                         u16 output_size)
{
    u16 frame_len;
    u16 crc;

    /* 先检查长度和指针，防止后续写越界。 */
    if (output == NULL || data_len > SELF_PROTO_MAX_DATA)
    {
        return 0;
    }
    if (data_len != 0 && data == NULL)
    {
        return 0;
    }

    frame_len = SELF_PROTO_FRAME_OVERHEAD + data_len;
    if (output_size < frame_len)
    {
        return 0;
    }

    /* 写入固定帧头、命令字和数据长度。 */
    output[0] = SELF_PROTO_HEADER_0;
    output[1] = SELF_PROTO_HEADER_1;
    output[2] = command;
    output[3] = data_len;

    /* LEN为0时没有DATA，不执行内存复制。 */
    if (data_len != 0)
    {
        memcpy(&output[4], data, data_len);
    }

    /* CRC不包含AA 55，只计算CMD、LEN和DATA。 */
    crc = self_protocol_crc16(&output[2], 2 + data_len);
    output[4 + data_len] = (u8)(crc & 0xFF);
    output[5 + data_len] = (u8)(crc >> 8);

    return frame_len;
}

/*
 * 从缓存头部删除count个字节。
 * 解析成功时删除一整帧；遇到错误时通常只删除一个字节重新找帧头。
 */
static void self_protocol_drop(self_protocol_ctx_t *ctx, u8 count)
{
    if (count >= ctx->used)
    {
        ctx->used = 0;
        return;
    }

    memmove(ctx->buffer, &ctx->buffer[count], ctx->used - count);
    ctx->used -= count;
}

/*
 * 尝试解析缓存中的所有完整帧。
 *
 * 返回前保留尚未收完整的半包；解析到完整帧时立即调用上层回调。
 */
static u16 self_protocol_process(self_protocol_ctx_t *ctx,
                                 self_protocol_frame_cb_t frame_cb,
                                 void *priv)
{
    u16 frame_count = 0;

    while (ctx->used != 0)
    {
        u8 data_len;
        u8 frame_len;
        u16 received_crc;
        u16 calculated_crc;

        /* 第一个字节不是0xAA，丢弃后继续寻找帧头。 */
        if (ctx->buffer[0] != SELF_PROTO_HEADER_0)
        {
            self_protocol_drop(ctx, 1);
            continue;
        }

        /* 只收到0xAA时先等待，避免把半个帧头丢掉。 */
        if (ctx->used < 2)
        {
            break;
        }

        /* 第二个帧头错误，只丢弃前面的0xAA并重新同步。 */
        if (ctx->buffer[1] != SELF_PROTO_HEADER_1)
        {
            self_protocol_drop(ctx, 1);
            continue;
        }

        /* 至少收到AA 55 CMD LEN后，才能读取数据长度。 */
        if (ctx->used < 4)
        {
            break;
        }

        data_len = ctx->buffer[3];
        if (data_len > SELF_PROTO_MAX_DATA)
        {
            /* 非法长度可能是假帧头，从下一字节重新查找。 */
            self_protocol_drop(ctx, 1);
            continue;
        }

        frame_len = SELF_PROTO_FRAME_OVERHEAD + data_len;
        if (ctx->used < frame_len)
        {
            /* 当前是半包，保留缓存等待下次self_protocol_feed补齐。 */
            break;
        }

        /* CRC按小端格式存放：低字节在前，高字节在后。 */
        received_crc = (u16)ctx->buffer[4 + data_len] |
                       ((u16)ctx->buffer[5 + data_len] << 8);
        calculated_crc = self_protocol_crc16(&ctx->buffer[2],
                                             2 + data_len);

        if (received_crc != calculated_crc)
        {
            /* CRC错误时不交给业务层，只丢一个字节后重新同步。 */
            self_protocol_drop(ctx, 1);
            continue;
        }

        /* 完整合法帧通过回调交给上层，协议层不解释命令含义。 */
        if (frame_cb != NULL)
        {
            frame_cb(priv,
                     ctx->buffer[2],
                     &ctx->buffer[4],
                     data_len);
        }

        frame_count++;
        self_protocol_drop(ctx, frame_len);
    }

    return frame_count;
}

/*
 * 流式接收入口。
 *
 * 逐字节加入小缓存并尝试解析，因此不依赖蓝牙回调的数据边界。
 * 同一套逻辑可以处理SPP字节流和BLE写特征数据。
 */
u16 self_protocol_feed(self_protocol_ctx_t *ctx,
                       const u8 *data,
                       u16 len,
                       self_protocol_frame_cb_t frame_cb,
                       void *priv)
{
    u16 frame_count = 0;
    u16 i;

    if (ctx == NULL || (data == NULL && len != 0))
    {
        return 0;
    }

    for (i = 0; i < len; i++)
    {
        if (ctx->used >= sizeof(ctx->buffer))
        {
            /* 理论上合法最大帧会及时取走，此分支用于异常兜底。 */
            ctx->used = 0;
        }

        ctx->buffer[ctx->used++] = data[i];
        frame_count += self_protocol_process(ctx, frame_cb, priv);
    }

    return frame_count;
}
