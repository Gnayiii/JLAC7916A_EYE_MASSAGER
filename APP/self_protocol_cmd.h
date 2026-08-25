#ifndef __SELF_PROTOCOL_CMD_H__
#define __SELF_PROTOCOL_CMD_H__

#include "typedef.h"

/*
 * ======================== 请求帧与应答帧 ========================
 *
 * 1. 手机发给设备的请求帧：
 *
 *     AA 55 CMD LEN DATA... CRC_L CRC_H
 *
 *     CMD       ：请求命令字，例如0x01表示设置开关机。
 *     LEN       ：DATA的字节数。
 *     DATA      ：命令参数。
 *     CRC_L/H   ：CRC-16/MODBUS低字节、高字节。
 *     CRC范围   ：从CMD开始，覆盖LEN和DATA，不包含AA 55。
 *
 * 2. 设备返回手机的应答帧：
 *
 *     AA 55 RESP_CMD 01 RESULT CRC_L CRC_H
 *
 *     RESP_CMD  ：请求CMD | 0x80，例如0x01的应答是0x81。
 *     01        ：应答DATA长度固定为1字节。
 *     RESULT    ：命令执行结果，取值见self_protocol_result_t。
 *
 * 示例：开机执行成功时，应答帧为：
 *
 *     AA 55 81 01 00 20 78
 *
 * 注意：CRC错误的请求帧会被self_protocol丢弃，不会进入本命令层，
 *       因此也不会产生应答帧。
 * ========================================================================
 * 按摩器命令表
 *
 * 请求帧仍使用self_protocol定义的格式：
 *     AA 55 CMD LEN DATA CRC_L CRC_H
 *
 * +------+-------------+-----+---------------------------+
 * | CMD  | 命令名称    | LEN | DATA                      |
 * +------+-------------+-----+---------------------------+
 * | 0x01 | 设置开关机  |  1  | 0x00关机，0x01开机        |
 * | 0x02 | 设置模式    |  1  | 0x01~0x04对应四种模式     |
 * +------+-------------+-----+---------------------------+
 *
 * 设置模式只允许在开机状态下执行，关机状态应返回ERROR_STATE。
 * 应答CMD等于请求CMD加上0x80，应答DATA只有一个执行结果字节。
 */

/* 请求命令字，只使用0x01~0x7F。 */
typedef enum {
    SELF_CMD_SET_POWER = 0x01,
    SELF_CMD_SET_MODE  = 0x02,
} self_protocol_cmd_t;

/* 请求参数长度。 */
#define SELF_CMD_SET_POWER_DATA_LEN    1
#define SELF_CMD_SET_MODE_DATA_LEN     1

/* SET_POWER的DATA[0]。 */
typedef enum {
    SELF_POWER_OFF = 0x00,
    SELF_POWER_ON  = 0x01,
} self_protocol_power_t;

/*
 * SET_MODE的DATA[0]。
 * 数值与当前App_mode.h中的MODE_COMFORT~MODE_AUTO保持一致。
 */
typedef enum {
    SELF_MODE_COMFORT   = 0x01,
    SELF_MODE_HOT       = 0x02,
    SELF_MODE_VIBRATION = 0x03,
    SELF_MODE_AUTO      = 0x04,
} self_protocol_mode_t;

/* 应答命令最高位置1，例如0x01的应答是0x81。 */
#define SELF_CMD_RESPONSE_FLAG        0x80
#define SELF_CMD_MAKE_RESPONSE(cmd)   ((u8)((cmd) | SELF_CMD_RESPONSE_FLAG))

/* 所有应答的DATA长度固定为1，DATA[0]表示执行结果。 */
#define SELF_CMD_RESPONSE_DATA_LEN    1

typedef enum {
    SELF_RESULT_OK              = 0x00, /* 执行成功 */
    SELF_RESULT_UNKNOWN_CMD     = 0x01, /* 未知命令 */
    SELF_RESULT_ERROR_LENGTH    = 0x02, /* DATA长度错误 */
    SELF_RESULT_ERROR_PARAMETER = 0x03, /* DATA参数错误 */
    SELF_RESULT_ERROR_STATE     = 0x04, /* 当前状态不允许执行 */
} self_protocol_result_t;

/*
 * 应答发送接口，由SPP或BLE提供具体实现。
 * data指向命令处理器的临时缓存，发送函数必须在返回前完成复制或发送。
 */
typedef int (*self_protocol_send_cb_t)(void *priv,
                                       const u8 *data,
                                       u16 len);

/* 保存当前接收通道对应的发送函数，用于从原通道返回应答。 */
typedef struct {
    self_protocol_send_cb_t send;
    void *send_priv;
} self_protocol_cmd_ctx_t;

/*
 * 完整协议帧的业务处理回调。
 * 可直接作为self_protocol_feed()的frame_cb参数。
 */
void self_protocol_cmd_handle(void *priv,
                              u8 command,
                              const u8 *data,
                              u8 data_len);

#endif
