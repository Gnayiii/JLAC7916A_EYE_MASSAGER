/*
 * @Author: LYY
 * @Date: 2026-01-22 20:08:56
 * @LastEditors: LYY
 * @LastEditTime: 2026-01-24 19:38:41
 * @FilePath: \fw-AC79_AIoT_SDK-release-AC79NN_SDK_V1.2.0\apps\demo\demo_edr\Inf\led.h
 * @Description: 
 * 
 * Copyright (c) 2026 by lby1415712033@gmail.com, All Rights Reserved. 
 */
#ifndef __LED_H
#define __LED_H

#include "system/includes.h"
#include "app_config.h"
#include "gpio.h"

#define LED1_PIN IO_PORTA_02
#define LED2_PIN IO_PORTA_03
#define LED3_PIN IO_PORTA_04
#define LED4_PIN IO_PORTA_05

/* 默认输出模式为推挽模式 */
void LED_turn_on(uint32_t led);
void LED_turn_off(uint32_t led);

#endif
