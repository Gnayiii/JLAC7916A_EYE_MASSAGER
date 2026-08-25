#ifndef __APP_MODE_H
#define __APP_MODE_H

#include "../Inf/led.h"
#include "../Inf/key.h"
#include "../Inf/hardware.h"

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

/* 蓝牙协议和其他控制入口共用的业务执行结果。 */
typedef enum
{
    APP_CONTROL_OK = 0,
    APP_CONTROL_ERROR_PARAMETER = -1,
    APP_CONTROL_ERROR_STATE = -2,
} APP_CONTROL_RESULT;

extern volatile LED_MODE led_mode;
extern volatile MODE_TYPE mode_type;
extern volatile uint8_t start_flag;
extern volatile uint8_t mp3_flag;
extern volatile uint8_t hw_on;   // 执行器可能处于开启状态（运行模式分派后=1，关机清理后=0）

void Mode_Init(void);
void Set_LED_mode(LED_MODE mode);
void LED_switch(void);
void MP3_switch(void);
void Mode_switch(void);

/* 线程安全的业务接口，协议层不要直接修改状态变量。 */
int App_Set_Power(uint8_t power);
int App_Set_Mode(MODE_TYPE mode);

#endif
