#ifndef PWM_HAL_H
#define PWM_HAL_H

#include "gpio_hal.h"

#define PWM_FREQUENCY_HZ 100
#define PWM_PERIOD_US (1000000 / PWM_FREQUENCY_HZ)

int pwm_run(GpioHandle *gpio,
            unsigned int brightness_percent,
            unsigned int duration_ms);

#endif