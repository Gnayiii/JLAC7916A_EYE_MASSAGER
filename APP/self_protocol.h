#ifndef __SELF_PROTOCOL_H__
#define __SELF_PROTOCOL_H__

#include "typedef.h"

/*
 * 二进制协议层
 *
 * 本模块只负责两件事：
 * 1. 把命令和数据编码成可以发送的完整协议帧；
 * 2. 从SPP/BLE收到的任意数据流中提取完整协议帧。
 *
 * 本模块不直接控制按摩器硬件，也不负责蓝牙发送。解析到完整帧后，
 * 通过回调把命令交给上层业务处理，因此SPP和BLE可以共用本模块。
 *
 * 帧格式：
 *
 * +--------+--------+-----+-----+----------+--------+--------+
 * |  0xAA  |  0x55  | CMD | LEN | DATA...  | CRC_L  | CRC_H  |
 * +--------+--------+-----+-----+----------+--------+--------+
 *    1字节    1字节   1字节 1字节  0~32字节   1字节    1字节
 *
 * CMD：命令字，由后续业务命令层定义。
 * LEN：DATA的字节数，最大为32。
 * CRC：CRC-16/MODBUS，小端发送，计算范围为CMD、LEN和DATA。
 *
 * 示例：命令0x01，数据为0x01时，参与CRC计算的数据是：
 *     01 01 01
 * 最终发送帧是：
 *     AA 55 01 01 01 CRC_L CRC_H
 */

#define SELF_PROTO_HEADER_0          0xAA
#define SELF_PROTO_HEADER_1          0x55
#define SELF_PROTO_MAX_DATA          32
#define SELF_PROTO_FRAME_OVERHEAD    6
#define SELF_PROTO_MAX_FRAME_SIZE    (SELF_PROTO_FRAME_OVERHEAD + SELF_PROTO_MAX_DATA)

/*
 * 每个通信通道都需要一个独立的解析上下文。
 * 以后接入时，SPP和BLE应各定义一个self_protocol_ctx_t变量，不能共用。
 */
typedef struct {
    u8 buffer[SELF_PROTO_MAX_FRAME_SIZE]; /* 保存尚未解析完成的数据 */
    u8 used;                             /* buffer中当前有效字节数 */
} self_protocol_ctx_t;

/*
 * 完整帧回调。
 *
 * command：解析出的命令字。
 * data：数据区首地址；没有数据时data_len为0。
 * data_len：数据区长度。
 * priv：调用self_protocol_feed时传入的用户参数。
 *
 * 注意：data指向协议内部缓存，只在本次回调执行期间有效。
 * 如果上层需要异步处理，必须在回调中把data复制到自己的缓冲区。
 */
typedef void (*self_protocol_frame_cb_t)(void *priv,
                                         u8 command,
                                         const u8 *data,
                                         u8 data_len);

/* 初始化或清空一个协议解析上下文。 */
void self_protocol_init(self_protocol_ctx_t *ctx);

/*
 * 计算CRC-16/MODBUS。
 * 标准测试数据"123456789"的计算结果应为0x4B37。
 */
u16 self_protocol_crc16(const u8 *data, u16 len);

/*
 * 把命令编码成完整发送帧。
 *
 * command：命令字。
 * data/data_len：命令数据及长度；长度为0时data可以为NULL。
 * output/output_size：调用方提供的输出缓冲及容量。
 *
 * 成功返回完整帧长度；参数错误、数据过长或输出空间不足时返回0。
 * output至少需要 SELF_PROTO_FRAME_OVERHEAD + data_len 字节。
 */
u16 self_protocol_encode(u8 command,
                         const u8 *data,
                         u8 data_len,
                         u8 *output,
                         u16 output_size);

/*
 * 向协议解析器输入一段数据。
 *
 * data可以是一条完整帧、半条帧、多条粘连帧，也可以包含错误数据。
 * 函数会自动缓存半包、拆分粘包，并在CRC错误后重新寻找帧头。
 * 返回本次调用成功解析出的完整帧数量。
 *
 * 典型用法：
 *
 *     static self_protocol_ctx_t spp_protocol;
 *
 *     self_protocol_init(&spp_protocol);
 *
 *     // 在SPP接收回调中调用
 *     self_protocol_feed(&spp_protocol,
 *                        received_data,
 *                        received_len,
 *                        command_callback,
 *                        NULL);
 */
u16 self_protocol_feed(self_protocol_ctx_t *ctx,
                       const u8 *data,
                       u16 len,
                       self_protocol_frame_cb_t frame_cb,
                       void *priv);

#endif
