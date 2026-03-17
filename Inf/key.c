#include "key.h"

#define KEY_LONG_TIME 1000 // 长按时间阈值，单位为ms，400×5ms=2000ms
#define KEY_SHORT_TIME 25  // 短按时间阈值，单位为ms，5×5ms=25ms

/**
 * @description: 初始化按键
 * @return {*}
 */
void Key_Init(void)
{
    /* 设置PA1为输入上拉模式 */
    gpio_direction_input(KEY_PIN);
    gpio_set_pull_up(KEY_PIN, 1);
}

/**
 * @description: 获取按键引脚状态
 * @return {*}
 */
uint8_t key_getnum(void)
{
    if (gpio_read(KEY_PIN) == 0)
    {
        return 1; // 按键按下
    }
    return 0; // 按键未按下
}

/**
 * @description: 获取按键状态（带消抖）
 * @return {*}
 */
uint8_t key_state_get(void)
{
    static uint8_t count = 0;
    static uint8_t current_state = 0; // 必须是static，保持状态
    count++;
    if (count >= 20) // 20ms消抖时间(每1ms进一次中断)
    {
        count = 0;
        current_state = key_getnum();
    }
    return current_state;
}

/**
 * @description: 获取按键事件（短按或长按）
 * @return {*}
 */
KEY_EVENT Key_event_get(void)
{
    static uint16_t key_time = 0;
    static uint8_t key_flag = 0;
    uint8_t key = key_state_get();
    if (key == 1) // 按键按下
    {
        key_time++;
        if (key_time >= KEY_LONG_TIME && key_flag == 0) // 1000ms为长按
        {
            key_flag = 1;
            return KEY_LONG;
        }
    }
    else // 按键释放
    {
        if (key_time >= KEY_SHORT_TIME && key_time < KEY_LONG_TIME && key_flag == 0) // 25ms为短按
        {
            key_time = 0;
            key_flag = 0;
            return KEY_SHORT;
        }
        key_time = 0;
        key_flag = 0;
    }
    return KEY_NONE;
}
