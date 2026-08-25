#include "self_protocol_cmd.h"
#include "self_protocol.h"
#include "App_mode.h"

/*
 * 命令处理流程：
 * 1. self_protocol解出完整且CRC正确的数据帧；
 * 2. self_protocol_cmd_handle()根据CMD选择命令处理函数；
 * 3. 命令处理函数校验DATA，再调用App_mode业务接口；
 * 4. 将业务执行结果编码为应答帧，从原SPP或BLE通道返回。
 */

/*
 * 校验并执行开关机命令。
 * DATA必须只有1字节，0x00表示关机，0x01表示开机。
 */
static self_protocol_result_t self_cmd_set_power(const u8 *data,
                                                  u8 data_len)
{
    int ret;

    /* 先校验长度，避免访问不存在的DATA[0]。 */
    if (data_len != SELF_CMD_SET_POWER_DATA_LEN) {
        return SELF_RESULT_ERROR_LENGTH;
    }

    /* 参数只允许0和1，其他值均为非法开关机参数。 */
    if (data == NULL || data[0] > SELF_POWER_ON) {
        return SELF_RESULT_ERROR_PARAMETER;
    }

    /* 协议层不直接修改start_flag，统一交给业务层处理。 */
    ret = App_Set_Power(data[0]);
    if (ret == APP_CONTROL_ERROR_PARAMETER) {
        return SELF_RESULT_ERROR_PARAMETER;
    }

    return SELF_RESULT_OK;
}

/*
 * 校验并执行模式设置命令。
 * DATA[0]只允许0x01~0x04，关机状态由App_Set_Mode()统一拒绝。
 */
static self_protocol_result_t self_cmd_set_mode(const u8 *data,
                                                 u8 data_len)
{
    int ret;

    /* 当前所有模式命令都只携带1字节参数。 */
    if (data_len != SELF_CMD_SET_MODE_DATA_LEN) {
        return SELF_RESULT_ERROR_LENGTH;
    }

    /* 越界的模式值不交给业务层，直接返回参数错误。 */
    if (data == NULL ||
        data[0] < SELF_MODE_COMFORT ||
        data[0] > SELF_MODE_AUTO) {
        return SELF_RESULT_ERROR_PARAMETER;
    }

    /* 协议模式编号与MODE_TYPE保持一致，可直接转换。 */
    ret = App_Set_Mode((MODE_TYPE)data[0]);

    /* 关机时不允许设置模式，向手机返回状态错误。 */
    if (ret == APP_CONTROL_ERROR_STATE) {
        return SELF_RESULT_ERROR_STATE;
    }

    /* 其他业务层错误统一映射为参数错误。 */
    if (ret != APP_CONTROL_OK) {
        return SELF_RESULT_ERROR_PARAMETER;
    }

    return SELF_RESULT_OK;
}

/*
 * 把执行结果编码成应答帧，并从接收命令的原通道返回。
 * request_command | 0x80生成应答CMD，例如0x02的应答是0x82。
 */
static void self_cmd_send_response(self_protocol_cmd_ctx_t *ctx,
                                   u8 request_command,
                                   self_protocol_result_t result)
{
    u8 data[SELF_CMD_RESPONSE_DATA_LEN];
    u8 frame[SELF_PROTO_MAX_FRAME_SIZE];
    u16 frame_len;

    /* 发送回调未注册时无法应答，直接返回。 */
    if (ctx == NULL || ctx->send == NULL) {
        return;
    }

    /* 应答DATA只有1字节，用于携带命令执行结果。 */
    data[0] = (u8)result;

    /* self_protocol_encode()负责填写帧头、长度和CRC。 */
    frame_len = self_protocol_encode(SELF_CMD_MAKE_RESPONSE(request_command),
                                     data,
                                     sizeof(data),
                                     frame,
                                     sizeof(frame));
    /* 编码成功后，调用当前通道的SPP或BLE发送函数。 */
    if (frame_len != 0) {
        ctx->send(ctx->send_priv, frame, frame_len);
    }
}

/*
 * 完整数据帧的命令分发入口。
 * priv指向当前通信通道的发送上下文；data指向请求帧的DATA区。
 */
void self_protocol_cmd_handle(void *priv,
                              u8 command,
                              const u8 *data,
                              u8 data_len)
{
    self_protocol_cmd_ctx_t *ctx = (self_protocol_cmd_ctx_t *)priv;
    self_protocol_result_t result;

    /* 根据CMD选择处理函数，未定义命令返回UNKNOWN_CMD。 */
    switch (command) {
    case SELF_CMD_SET_POWER:
        result = self_cmd_set_power(data, data_len);
        break;

    case SELF_CMD_SET_MODE:
        result = self_cmd_set_mode(data, data_len);
        break;

    default:
        result = SELF_RESULT_UNKNOWN_CMD;
        break;
    }

    /* 无论执行成功还是失败，都返回一条带结果码的应答帧。 */
    self_cmd_send_response(ctx, command, result);
}
