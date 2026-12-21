
#ifndef PWM_HAL_H
#define PWM_HAL_H

#include <periphery/pwm.h>

#define PWM_CHIP 0

#define LED1_PWM_CHANNEL 2
#define LED2_PWM_CHANNEL 3

#define PWM_FREQUENCY_HZ 1000
#define PWM_PERIOD_NS (1000000000ULL / PWM_FREQUENCY_HZ)

typedef struct
{
    pwm_t *handle;
} PwmHandle;

int pwm_hal_init(PwmHandle *pwm, unsigned int channel);

int pwm_hal_set_brightness(PwmHandle *pwm,
                           unsigned int brightness_percent);

int pwm_hal_close(PwmHandle *pwm);

#endif
