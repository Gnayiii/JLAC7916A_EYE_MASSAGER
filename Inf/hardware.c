#include "hardware.h"

/**
 * @description: 打开加热功能
 * @return {*}
 */
void Hot_on(void)
{
    gpio_direction_output(HOT_PIN_1, 1);
    gpio_direction_output(HOT_PIN_2, 1);
}

/**
 * @description: 关闭加热功能
 * @return {*}
 */
void Hot_off(void)
{
    gpio_direction_output(HOT_PIN_1, 0);
    gpio_direction_output(HOT_PIN_2, 0);
}

/* PWM设备句柄 */
void *pwm0_dev_handl = NULL;
void *pwm1_dev_handl = NULL;
/* 控制参数 */
struct pwm_platform_data pwm0 = {0};
struct pwm_platform_data pwm1 = {0};

/**
 * @description: 初始化震动模式
 * @return {*}
 */
void Shock_Init(void)
{
    /* 初始化添加PWM通道 */
    pwm0_dev_handl = dev_open("pwm0", &pwm0);
    pwm1_dev_handl = dev_open("pwm1", &pwm1);

    dev_ioctl(pwm0_dev_handl, PWM_ADD_CHANNEL, (u32)&pwm0);
    dev_ioctl(pwm1_dev_handl, PWM_ADD_CHANNEL, (u32)&pwm1);

    /* 后续修改占空比 */
    // pwm0.duty = 80;
    // dev_write(pwm0_dev_handl, (void *)&pwm0, 0);
    // pwm1.duty = 80;
    // dev_write(pwm1_dev_handl, (void *)&pwm1, 0);

    /* 设置初始状态为停止 */
    dev_ioctl(pwm0_dev_handl, PWM_STOP, (u32)&pwm0);
    dev_ioctl(pwm1_dev_handl, PWM_STOP, (u32)&pwm1);
}

/**
 * @description: 停止震动
 * @return {*}
 */
void Shock_stop(void)
{
    dev_ioctl(pwm0_dev_handl, PWM_STOP, (u32)&pwm0);
    dev_ioctl(pwm1_dev_handl, PWM_STOP, (u32)&pwm1);
}

/**
 * @description: 开启震动
 * @return {*}
 */
void Shock_run(void)
{
    dev_ioctl(pwm0_dev_handl, PWM_RUN, (u32)&pwm0);
    dev_ioctl(pwm1_dev_handl, PWM_RUN, (u32)&pwm1);
}

/**
 * @description: 开启气泵
 * @return {*}
 */
void Pump_on(void)
{
    gpio_direction_output(PUMP_PIN, 1);
}

/**
 * @description: 关闭气泵
 * @return {*}
 */
void Pump_off(void)
{
    gpio_direction_output(PUMP_PIN, 0);
}

/**
 * @description: 开启充气阀
 * @return {*}
 */
void Invalve_on(void)
{
    gpio_direction_output(INVALVE_PIN, 1);
}

/**
 * @description: 关闭充气阀
 * @return {*}
 */
void Invalve_off(void)
{
    gpio_direction_output(INVALVE_PIN, 0);
}

/**
 * @description: 开启放气阀
 * @return {*}
 */
void Outvalve_on(void)
{
    gpio_direction_output(OUTVALVE_PIN, 1);
}

/**
 * @description: 关闭放气阀
 * @return {*}
 */
void Outvalve_off(void)
{
    gpio_direction_output(OUTVALVE_PIN, 0);
}
