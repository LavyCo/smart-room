#define _POSIX_C_SOURCE 200809L

#include <time.h>
#include <errno.h>
#include <stddef.h>
#include "pwm_hal.h"

static int sleep_us(unsigned int microseconds)
{
    struct timespec delay;

    delay.tv_sec = microseconds / 1000000;
    delay.tv_nsec = (microseconds % 1000000) * 1000L;

    while (nanosleep(&delay, &delay) == -1)
    {
        if (errno != EINTR)
            return -1;
    }

    return 0;
}

int pwm_run(GpioHandle *gpio,
            unsigned int brightness_percent,
            unsigned int duration_ms)
{
    unsigned int on_time;
    unsigned int off_time;
    unsigned int cycles;

    if (gpio == NULL || brightness_percent > 100)
        return -1;

    on_time = PWM_PERIOD_US * brightness_percent / 100;
    off_time = PWM_PERIOD_US - on_time;

    cycles = duration_ms / (PWM_PERIOD_US / 1000);

    for (unsigned int i = 0; i < cycles; i++)
    {
        if (on_time > 0)
        {
            if (gpio_write(gpio, 1) != 0)
                goto error;

            if (sleep_us(on_time) != 0)
                goto error;
        }

        if (off_time > 0)
        {
            if (gpio_write(gpio, 0) != 0)
                goto error;

            if (sleep_us(off_time) != 0)
                goto error;
        }
    }

    return gpio_write(gpio, 0);

error:
    gpio_write(gpio, 0);
    return -1;
}