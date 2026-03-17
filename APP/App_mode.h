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

extern LED_MODE led_mode;
extern MODE_TYPE mode_type;
extern uint8_t start_flag;
extern uint8_t mp3_flag;

void Mode_Init(void);
void Set_LED_mode(LED_MODE mode);
void LED_switch(void);
void MP3_switch(void);
void Comfort_mode(void);
void Mode_switch(void);
void Simulate_Long_Press(void);  // 模拟长按事件（用于蓝牙控制）

#endif
