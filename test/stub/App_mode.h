#ifndef STUB_APP_MODE_H
#define STUB_APP_MODE_H

/* ================= 替身 App_mode.h（PC 单元测试用） =================
 * 真 App_mode.h 在 ../APP 下，里面 include 芯片头文件（led/key/hardware），PC 编译不过。
 * 本替身通过 -include stub/App_mode.h 注入被测文件所在的编译单元：
 *   - 枚举/类型/全局量声明：与真 App_mode.h、真 Inf 各头文件一一对应；
 *   - Inf 层硬件函数原型：由测试文件提供"计数替身"定义；
 *   - local_irq_disable/enable：PC 单线程 no-op（真实现关中断，见 portmacro.h）。
 * 真 App_mode.h 被 -D__APP_MODE_H 跳过，真 Inf 头未被包含。 */

#include <stdint.h>
#include <stdio.h>

/* ---- 与真 App_mode.h 一致的枚举 ---- */
typedef enum
{
    LED_NONE = 0,
    LED_ONE,
    LED_TWO,
    LED_THREE,
    LED_FOUR,
} LED_MODE;

typedef enum
{
    MODE_SHUTDOWN = 0,
    MODE_COMFORT,
    MODE_HOT,
    MODE_VIBRATION,
    MODE_AUTO,
    MODE_NONE,
} MODE_TYPE;

typedef enum
{
    APP_CONTROL_OK = 0,
    APP_CONTROL_ERROR_PARAMETER = -1,
    APP_CONTROL_ERROR_STATE = -2,
} APP_CONTROL_RESULT;

/* 与真 key.h 一致 */
typedef enum
{
    KEY_NONE = 0,
    KEY_SHORT,
    KEY_LONG,
} KEY_EVENT;

/* ---- 引脚宏（真值在 Inf/led.h，PC 只当整数用） ---- */
#define LED1_PIN 0
#define LED2_PIN 1
#define LED3_PIN 2
#define LED4_PIN 3

/* ---- 全局量：真定义在 App_mode.c，volatile 与真文件一致 ---- */
extern volatile LED_MODE led_mode;
extern volatile MODE_TYPE mode_type;
extern volatile uint8_t  start_flag;
extern volatile uint8_t  mp3_flag;
extern volatile uint8_t  shutdown_flag;
extern volatile uint8_t  hot_flag;
extern volatile uint8_t  vib_flag;
extern volatile uint8_t  auto_flag;
extern volatile uint8_t  pump_flag;
extern volatile uint16_t mode_time;
extern volatile uint8_t  hw_on;   /* 执行器可能处于开启状态（运行模式分派后=1，关机清理后=0） */

/* ---- Inf 层函数原型（由测试文件定义计数替身） ---- */
void Hot_on(void);
void Hot_off(void);
void Shock_Init(void);
void Shock_stop(void);
void Shock_run(void);
void Pump_on(void);
void Pump_off(void);
void Invalve_on(void);
void Invalve_off(void);
void Outvalve_on(void);
void Outvalve_off(void);
void LED_turn_on(uint32_t led);
void LED_turn_off(uint32_t led);
void Key_Init(void);
KEY_EVENT Key_event_get(void);

/* ---- 业务层函数（App_mode.c 定义） ---- */
void Mode_Init(void);
void Set_LED_mode(LED_MODE mode);
void LED_switch(void);
void MP3_switch(void);
void Mode_switch(void);
int App_Set_Power(uint8_t power);
int App_Set_Mode(MODE_TYPE mode);
int app_play_tone_file(const char *path);

/* ---- 临界区替身：PC 单线程 no-op（真实现见 portmacro.h 的 local_irq_disable） ---- */
static inline void local_irq_disable(void) {}
static inline void local_irq_enable(void) {}

#endif
