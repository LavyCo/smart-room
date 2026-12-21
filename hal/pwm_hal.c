
#include <stdio.h>
#include <stddef.h>
#include "pwm_hal.h"

int pwm_hal_init(PwmHandle *pwm, unsigned int channel)
{
    if (pwm == NULL || pwm->handle != NULL)
        return -1;

    pwm->handle = pwm_new();

    if (pwm->handle == NULL)
        return -1;

    if (pwm_open(pwm->handle, PWM_CHIP, channel) != 0)
        goto open_error;

    if (pwm_disable(pwm->handle) != 0)
        goto config_error;

    if (pwm_set_duty_cycle_ns(pwm->handle, 0) != 0)
        goto config_error;

    if (pwm_set_period_ns(pwm->handle, PWM_PERIOD_NS) != 0)
        goto config_error;

    if (pwm_enable(pwm->handle) != 0)
        goto config_error;

    return 0;

config_error:
    fprintf(stderr, "PWM configuration failed: %s\n",
            pwm_errmsg(pwm->handle));

    pwm_close(pwm->handle);
    pwm_free(pwm->handle);
    pwm->handle = NULL;

    return -1;

open_error:
    fprintf(stderr, "PWM open failed: %s\n",
            pwm_errmsg(pwm->handle));

    pwm_free(pwm->handle);
    pwm->handle = NULL;

    return -1;
}

int pwm_hal_set_brightness(PwmHandle *pwm,
                           unsigned int brightness_percent)
{
    uint64_t duty_cycle_ns;

    if (pwm == NULL || pwm->handle == NULL ||
        brightness_percent > 100)
        return -1;

    duty_cycle_ns = PWM_PERIOD_NS * brightness_percent / 100;

    if (pwm_set_duty_cycle_ns(pwm->handle, duty_cycle_ns) != 0)
    {
        fprintf(stderr, "PWM brightness failed: %s\n",
                pwm_errmsg(pwm->handle));

        return -1;
    }

    return 0;
}

int pwm_hal_close(PwmHandle *pwm)
{
    int result = 0;

    if (pwm == NULL || pwm->handle == NULL)
        return -1;

    if (pwm_set_duty_cycle_ns(pwm->handle, 0) != 0)
        result = -1;

    if (pwm_disable(pwm->handle) != 0)
        result = -1;

    if (pwm_close(pwm->handle) != 0)
        result = -1;

    pwm_free(pwm->handle);
    pwm->handle = NULL;

    return result;
}
