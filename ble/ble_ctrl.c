#include "system/includes.h"                 // SDK 系统总头文件（printf/log 等）
#include "app_config.h"                      // 工程配置宏（TCFG_USER_BLE_ENABLE 等）
#include "btstack/le/le_user.h"              // BLE server 操作表结构/接口：struct ble_server_operation_t
#include "third_party/common/ble_user.h"     // BLE 状态枚举：ble_state_e
#include "self_protocol.h"                   // 自定义协议帧解析
#include "self_protocol_cmd.h"               // 按摩器命令处理

#if TCFG_USER_BLE_ENABLE                    /* 仅在使能 BLE 时编译本模块 */

static struct ble_server_operation_t *ble_op = NULL;   /* 保存 BLE server 操作表指针，供回包使用 */
static self_protocol_ctx_t ble_protocol_ctx;            /* BLE独立接收缓存 */
static self_protocol_cmd_ctx_t ble_cmd_ctx;             /* BLE应答发送上下文 */

/* 把协议应答通过AE02 Notify返回手机。 */
static int ble_protocol_send(void *priv, const u8 *data, u16 len)
{
    (void)priv;
    if (ble_op == NULL || ble_op->send_data == NULL) {
        return -1;
    }

    return ble_op->send_data(NULL, (u8 *)data, len);
}

/* BLE收包回调：数据支持半包、粘包和连续多帧。 */
static void ble_recieve_cbk(void *priv, void *buf, u16 len)
{
    (void)priv;
    self_protocol_feed(&ble_protocol_ctx,
                       (const u8 *)buf,
                       len,
                       self_protocol_cmd_handle,
                       &ble_cmd_ctx);
}

/* BLE 状态回调：连接/断开/广播等状态变化时打印日志 */
static void ble_state_cbk(void *priv, ble_state_e state)
{
    (void)priv;
    printf("ble state change: %d\n", (int)state);    /* 打印 BLE 状态值，便于调试 */

    if (state == BLE_ST_CONNECT || state == BLE_ST_DISCONN) {
        /* 连接边界清空缓存，防止不同连接之间拼接残留半包。 */
        self_protocol_init(&ble_protocol_ctx);
    }
}

void ble_ctrl_init(void)
{
    printf("ble_ctrl_init\n");               /* 打印初始化日志 */
    self_protocol_init(&ble_protocol_ctx);
    ble_cmd_ctx.send = ble_protocol_send;
    ble_cmd_ctx.send_priv = NULL;
    ble_get_server_operation_table(&ble_op); /* 从官方 le_trans_data 拿 BLE server 操作表 */
    if (ble_op) {                            /* 操作表获取成功才注册回调 */
        ble_op->regist_recieve_cbk(0, (void *)ble_recieve_cbk);   /* 注册收包回调（AE01 写触发） */
        ble_op->regist_state_cbk(0, (void *)ble_state_cbk);      /* 注册状态回调 */
    }
}

#endif                                       /* #if TCFG_USER_BLE_ENABLE 结束 */
