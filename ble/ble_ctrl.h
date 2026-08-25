#ifndef __BLE_CTRL_H    // 头文件保护宏：防止同一文件被重复包含
#define __BLE_CTRL_H

/* 注册 BLE 收包/状态回调（在 BT_STATUS_INIT_OK 中、bt_ble_init 之前调用） */
void ble_ctrl_init(void);

#endif                  // 头文件保护宏结束
