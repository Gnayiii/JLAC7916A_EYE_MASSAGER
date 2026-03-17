#include "led.h"

void LED_turn_on(uint32_t led)
{
    gpio_direction_output(led, 0);
}

void LED_turn_off(uint32_t led)
{
    gpio_direction_output(led, 1);
}
