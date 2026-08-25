#include "App_mode.h"
#include "app_config.h"
#include "btstack/avctp_user.h"

volatile LED_MODE led_mode = LED_NONE;        // LED初始状态
volatile uint8_t start_flag = 0;              // 开关机状态: 0为关机，1为开机
volatile MODE_TYPE mode_type = MODE_SHUTDOWN; // 切换模式（初始模式为关机状态）
volatile uint8_t mp3_flag = 0;                // 音频切换标志位
volatile uint8_t shutdown_flag = 0;           // 关机模式标志位
volatile uint8_t hot_flag = 0;                // 加热模式标志位
volatile uint8_t vib_flag = 0;                // 震动模式标志位
volatile uint8_t auto_flag = 0;               // 自动模式标志位
volatile uint8_t pump_flag = 0;               // 气泵状态标志位
volatile uint16_t mode_time = 0;              // 模式计时器
volatile uint8_t hw_on = 0;                   // 执行器可能处于开启状态（运行模式分派后=1，关机清理后=0）

extern int app_play_tone_file(const char *path);

static void Mode_all_off(void);

/* 根据业务模式得到LED显示级别。 */
static LED_MODE Mode_to_led(MODE_TYPE mode)
{
    switch (mode)
    {
    case MODE_COMFORT:
        return LED_ONE;
    case MODE_HOT:
        return LED_TWO;
    case MODE_VIBRATION:
        return LED_THREE;
    case MODE_AUTO:
        return LED_FOUR;
    case MODE_SHUTDOWN:
    default:
        return LED_NONE;
    }
}

/* 调用前必须已进入临界区。 */
static void Mode_set_power_locked(uint8_t power)
{
    start_flag = power;
    mode_type = power ? MODE_COMFORT : MODE_SHUTDOWN;
    led_mode = Mode_to_led(mode_type);
    mp3_flag = 1;
}


/**
 * @description: 控制LED的亮灭状态
 * @return {*}
 */
void Set_LED_mode(LED_MODE mode)
{
    switch (mode)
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
    Mode_all_off();
    hw_on = 0;
}

/**
 * @description: 切换不同模式LED显示状态
 * @return {*}
 */
void LED_switch(void)
{
    KEY_EVENT key_event = Key_event_get();
    local_irq_disable();   /* 临界区：本函数在1ms定时器ISR中运行，防与任务上下文并发读写共享状态 */
    /* 长按按键 */
    if (key_event == KEY_LONG)
    {
        /* 实体按键和协议命令共用同一套开关机状态逻辑。 */
        Mode_set_power_locked(start_flag ? 0 : 1);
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
    led_mode = Mode_to_led(mode_type);
    local_irq_enable();

    Set_LED_mode(led_mode); /* GPIO刷新（硬件调用放临界区外） */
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

/* 5个执行器全关（关机时一次性调用） */
static void Mode_all_off(void)
{
    Hot_off();
    Shock_stop();
    Pump_off();
    Invalve_off();
    Outvalve_off();
}

/* 关机：全关执行器 + 复位模式标志 + 清零计时（shutdown_flag=1仅作"已关机"状态标记，非闩锁） */
static void Mode_Shutdown(void)
{
    shutdown_flag = 1;
    hot_flag = 0;
    vib_flag = 0;
    auto_flag = 0;
    pump_flag = 0;
    mode_time = 0;
    Mode_all_off();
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
    MODE_TYPE current_mode = mode_type;

    /* 整个周期使用一种模式快照 */
    if (current_mode != MODE_SHUTDOWN)
    {
        hw_on = 1;   /* 运行模式分派：执行器可能被开启，标记"待关机兜底" */
    }
    switch (current_mode)
    {
    case MODE_SHUTDOWN:
        /* 防重复+防竞态：仅当"可能有执行器开着"(hw_on)才全关一次并清0，
         * 后续节拍跳过不再重复关；若并发误开，下一节拍hw_on仍为1→自愈关回。 */
        if (hw_on)
        {
            Mode_Shutdown();
            hw_on = 0;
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
            mode_time = 0;   /* 重置模式计时，防止继承上一模式残留时间 */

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
            mode_time = 0;   /* 重置计时：进热敷走预热段（<90先不加热） */
            Shock_stop();    /* 进热敷先停震，保证热↔震互斥 */
            Pump_on();       /* 各模式自开气泵（基础按摩，不经COMFORT也能供气） */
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
            mode_time = 0;   /* 重置计时，避免继承热敷残留时间 */
            Hot_off();       /* 进震动先关加热，保证热↔震互斥 */
            Pump_on();       /* 各模式自开气泵（基础按摩） */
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
            mode_time = 0;   /* 重置计时，避免继承上一模式残留时间 */
            Pump_on();       /* 各模式自开气泵（基础按摩） */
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
 * @brief 设置开关机状态
 * @param power 0=关机，1=开机
 * @return APP_CONTROL_RESULT
 */
int App_Set_Power(uint8_t power)
{
    LED_MODE next_led;
    uint8_t changed = 0;

    if (power > 1)
    {
        return APP_CONTROL_ERROR_PARAMETER;
    }

    local_irq_disable();
    if (start_flag != power)
    {
        Mode_set_power_locked(power);
        changed = 1;
    }
    next_led = led_mode;
    local_irq_enable();

    /* GPIO操作放在临界区外，缩短关中断时间。 */
    if (changed)
    {
        Set_LED_mode(next_led);
    }

    return APP_CONTROL_OK;
}

/**
 * @brief 设置按摩模式
 * @note 只有开机状态允许设置模式
 * @return APP_CONTROL_RESULT
 */
int App_Set_Mode(MODE_TYPE mode)
{
    LED_MODE next_led;
    uint8_t changed = 0;

    if (mode < MODE_COMFORT || mode > MODE_AUTO)
    {
        return APP_CONTROL_ERROR_PARAMETER;
    }

    local_irq_disable();
    if (start_flag == 0)
    {
        local_irq_enable();
        return APP_CONTROL_ERROR_STATE;
    }

    if (mode_type != mode)
    {
        mode_type = mode;
        led_mode = Mode_to_led(mode);
        mp3_flag = 1;
        changed = 1;
    }
    next_led = led_mode;
    local_irq_enable();

    if (changed)
    {
        Set_LED_mode(next_led);
    }

    return APP_CONTROL_OK;
}
