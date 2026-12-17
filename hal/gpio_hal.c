#include <gpiod.h>
#include <stddef.h>
#include "gpio_hal.h"

static int gpio_init(GpioHandle *gpio, unsigned int pin)
{
    if (gpio == NULL)
        return -1;

    gpio->chip = NULL;
    gpio->line = NULL;

    gpio->chip = gpiod_chip_open(GPIO_CHIP);

    if (gpio->chip == NULL)
        return -1;

    gpio->line = gpiod_chip_get_line(gpio->chip, pin);

    if (gpio->line == NULL)
    {
        gpio_close(gpio);
        return -1;
    }

    return 0;
}

int gpio_init_output(GpioHandle *gpio,
                     unsigned int pin,
                     int initial_value)
{
    if (gpio_init(gpio, pin) != 0)
        return -1;

    if (gpiod_line_request_output(gpio->line,
                                  "smart-room",
                                  initial_value) < 0)
    {
        gpio_close(gpio);
        return -1;
    }

    return 0;
}

int gpio_init_input(GpioHandle *gpio,
                    unsigned int pin)
{
    if (gpio_init(gpio, pin) != 0)
        return -1;

    if (gpiod_line_request_input(gpio->line,
                                 "smart-room") < 0)
    {
        gpio_close(gpio);
        return -1;
    }

    return 0;
}

int gpio_write(GpioHandle *gpio, int value)
{
    if (gpio == NULL || gpio->line == NULL)
        return -1;

    return gpiod_line_set_value(gpio->line, value);
}

int gpio_read(GpioHandle *gpio)
{
    if (gpio == NULL || gpio->line == NULL)
        return -1;

    return gpiod_line_get_value(gpio->line);
}

void gpio_close(GpioHandle *gpio)
{
    if (gpio == NULL)
        return;

    if (gpio->line != NULL)
    {
        gpiod_line_release(gpio->line);
        gpio->line = NULL;
    }

    if (gpio->chip != NULL)
    {
        gpiod_chip_close(gpio->chip);
        gpio->chip = NULL;
    }
}