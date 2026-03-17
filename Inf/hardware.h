#ifndef __HARDWARE_H
#define __HARDWARE_H

#include "system/includes.h"
#include "app_config.h"
#include "gpio.h"
#include "asm/pwm.h"
#include "device/device.h"

/* 加热模块引脚 */
#define HOT_PIN_1 IO_PORTC_02
#define HOT_PIN_2 IO_PORTC_03
/* 气泵引脚 */
#define PUMP_PIN IO_PORTC_04
/* 开关气阀引脚 */
#define INVALVE_PIN IO_PORTC_05  // 充气
#define OUTVALVE_PIN IO_PORTC_06 // 放气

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

#endif
