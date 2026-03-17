/*
 * @Author: LYY
 * @Date: 2026-01-22 20:08:40
 * @LastEditors: LYY
 * @LastEditTime: 2026-01-24 19:38:55
 * @FilePath: \fw-AC79_AIoT_SDK-release-AC79NN_SDK_V1.2.0\apps\demo\demo_edr\Inf\key.h
 * @Description: 
 * 
 * Copyright (c) 2026 by lby1415712033@gmail.com, All Rights Reserved. 
 */
#ifndef __KEY_H
#define __KEY_H

#include "system/includes.h"
#include "app_config.h"
#include "gpio.h"

#define KEY_PIN IO_PORTA_01

typedef enum{
    KEY_NONE = 0,
    KEY_SHORT,
    KEY_LONG,
}KEY_EVENT;

void Key_Init(void);
KEY_EVENT Key_event_get(void);

#endif
