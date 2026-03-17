#include "App_mode.h"
#include "app_config.h"
#include "btstack/avctp_user.h"

extern int app_play_tone_file(const char *path);

LED_MODE led_mode = LED_NONE;        // LED初始状态
uint8_t start_flag = 0;              // 开关机状态: 0为关机，1为开机
MODE_TYPE mode_type = MODE_SHUTDOWN; // 切换模式（初始模式为关机状态）
uint8_t mp3_flag = 0;                // 音频切换标志位
uint8_t shutdown_flag = 0;           // 关机模式标志位
uint8_t hot_flag = 0;                // 加热模式标志位
uint8_t vib_flag = 0;                // 震动模式标志位
uint8_t auto_flag = 0;               // 自动模式标志位
uint8_t pump_flag = 0;               // 气泵状态标志位
uint16_t mode_time = 0;              // 模式计时器

/**
 * @description: 控制LED的亮灭状态
 * @return {*}
 */
void Set_LED_mode(LED_MODE led_mode)
{
    switch (led_mode)
    {
    case LED_NONE:
        LED_turn_off(LED1_PIN);
        LED_turn_off(LED2_PIN);
        LED_turn_off(LED3_PIN);
        LED_turn_off(LED4_PIN);
        break;
    case LED_ONE:
        LED_turn_on(LED1_PIN);
        LED_turn_off(LED2_PIN);
        LED_turn_off(LED3_PIN);
        LED_turn_off(LED4_PIN);
        break;
    case LED_TWO:
        LED_turn_on(LED1_PIN);
        LED_turn_on(LED2_PIN);
        LED_turn_off(LED3_PIN);
        LED_turn_off(LED4_PIN);
        break;
    case LED_THREE:
        LED_turn_on(LED1_PIN);
        LED_turn_on(LED2_PIN);
        LED_turn_on(LED3_PIN);
        LED_turn_off(LED4_PIN);
        break;
    case LED_FOUR:
        LED_turn_on(LED1_PIN);
        LED_turn_on(LED2_PIN);
        LED_turn_on(LED3_PIN);
        LED_turn_on(LED4_PIN);
        break;
    default:
        break;
    }
}

/**
 * @description: 初始化
 * @return {*}
 */
void Mode_Init(void)
{
    Key_Init();
    Shock_Init();
}

/**
 * @description: 切换不同模式LED显示状态
 * @return {*}
 */
void LED_switch(void)
{
    KEY_EVENT key_event = Key_event_get();
    /* 长按按键 */
    if (key_event == KEY_LONG)
    {
        if (start_flag == 0)
        {
            start_flag = 1; // 开机
            mode_type = MODE_COMFORT;
        }
        else
        {
            start_flag = 0; // 关机
            mode_type = MODE_SHUTDOWN;
        }
        mp3_flag = 1; // 切换模式时播放提示音
    }
    /* 短按按键 */
    else if (key_event == KEY_SHORT)
    {
        if (start_flag == 1) // 仅在开机状态下切换模式
        {
            mode_type++;
            if (mode_type == MODE_NONE)
            {
                mode_type = MODE_COMFORT;
            }
            mp3_flag = 1; // 切换模式时播放提示音
        }
    }
    switch (mode_type)
    {
    case MODE_SHUTDOWN:
        led_mode = LED_NONE;
        break;
    case MODE_COMFORT:
        led_mode = LED_ONE;
        break;
    case MODE_HOT:
        led_mode = LED_TWO;
        break;
    case MODE_VIBRATION:
        led_mode = LED_THREE;
        break;
    case MODE_AUTO:
        led_mode = LED_FOUR;
        break;
    default:
        break;
    }
    Set_LED_mode(led_mode);
}

/**
 * @description: 切换不同模式时播放提示音
 * @return {*}
 */
void MP3_switch(void)
{
    char path[64];
    switch (mode_type)
    {
    case MODE_SHUTDOWN:
        sprintf(path, "%s%s", CONFIG_VOICE_PROMPT_FILE_PATH, "SHUTDOWN.mp3");
        break;
    case MODE_COMFORT:
        sprintf(path, "%s%s", CONFIG_VOICE_PROMPT_FILE_PATH, "MODE1.mp3");
        break;
    case MODE_HOT:
        sprintf(path, "%s%s", CONFIG_VOICE_PROMPT_FILE_PATH, "MODE2.mp3");
        break;
    case MODE_VIBRATION:
        sprintf(path, "%s%s", CONFIG_VOICE_PROMPT_FILE_PATH, "MODE3.mp3");
        break;
    case MODE_AUTO:
        sprintf(path, "%s%s", CONFIG_VOICE_PROMPT_FILE_PATH, "MODE4.mp3");
        break;
    default:
        break;
    }
    app_play_tone_file(path);
}

/**
 * @description: 舒适模式功能实现
 * @return {*}
 */
static void Comfort_mode(void)
{
    mode_time++; // 50ms执行一次
    /* 假设3s充满气，缓慢放气1.5s，停0.5s，开0.5s */
    if (mode_time <= 60)
    {
        if (mode_time % 20 < 10)
        {
            Invalve_off();
            Outvalve_off();
        }
        else
        {
            Outvalve_on();
        }
    }
    /* 快速放气1.5s */
    else if (mode_time <= 90)
    {
        Outvalve_on();
    }
    /* 快速充气1.5s */
    else if (mode_time <= 120)
    {
        Outvalve_off();
        Invalve_on();
    }
    /* 缓慢充气1.5s直到充满气，停0.5s，开0.5s */
    else if (mode_time <= 180)
    {
        if ((mode_time - 120) % 20 < 10)
        {
            Invalve_off();
        }
        else
        {
            Invalve_on();
        }
    }
    else
    {
        mode_time = 0;
        Invalve_off();
        Outvalve_off();
    }
}

/**
 * @description: 切换不同模式功能实现
 * @return {*}
 */
void Mode_switch(void)
{
    switch (mode_type)
    {
    case MODE_SHUTDOWN:

        if (shutdown_flag == 0)
        {
            vib_flag = 0;
            auto_flag = 0;
            hot_flag = 0;
            pump_flag = 0;
            shutdown_flag = 1;

            // 硬件控制
            Hot_off();
            Shock_stop();
            Pump_off();
            Invalve_off();
            Outvalve_off();
        }
        break;
    case MODE_COMFORT:
        if (pump_flag == 0)
        {
            vib_flag = 0;
            auto_flag = 0;
            hot_flag = 0;
            shutdown_flag = 0;
            pump_flag = 1;

            // 硬件控制
            Hot_off();
            Shock_stop();
            Invalve_off();
            Outvalve_off();

            Pump_on();
        }
        Comfort_mode();
        break;
    case MODE_HOT:
        if (hot_flag == 0)
        {
            vib_flag = 0;
            auto_flag = 0;
            pump_flag = 0;
            shutdown_flag = 0;
            hot_flag = 1;
        }
        if (mode_time < 90)
        {
            Hot_off();
        }
        else
        {
            Hot_on();
        }
        Comfort_mode();
        break;
    case MODE_VIBRATION:
        if (vib_flag == 0)
        {
            vib_flag = 1;
            auto_flag = 0;
            pump_flag = 0;
            shutdown_flag = 0;
            hot_flag = 0;
        }
        if (mode_time < 90)
        {
            Shock_stop();
        }
        else
        {
            Shock_run();
        }
        Comfort_mode();
        break;
    case MODE_AUTO:
        if (auto_flag == 0)
        {
            auto_flag = 1;
            vib_flag = 0;
            pump_flag = 0;
            shutdown_flag = 0;
            hot_flag = 0;
        }
        if (mode_time < 90)
        {
            Hot_off();
            Shock_stop();
        }
        else
        {
            Hot_on();
            Shock_run();
        }
        Comfort_mode();
        break;
    default:
        break;
    }
}

/**
 * @description: 模拟长按事件（用于蓝牙指令控制）
 * @return {*}
 */
void Simulate_Long_Press(void)
{
    if (start_flag == 0)
    {
        start_flag = 1; // 开机
        mode_type = MODE_COMFORT;
    }
    else
    {
        start_flag = 0; // 关机
        mode_type = MODE_SHUTDOWN;
    }
    mp3_flag = 1; // 切换模式时播放提示音

    // 更新LED显示
    switch (mode_type)
    {
    case MODE_SHUTDOWN:
        led_mode = LED_NONE;
        break;
    case MODE_COMFORT:
        led_mode = LED_ONE;
        break;
    default:
        break;
    }
    Set_LED_mode(led_mode);
}
