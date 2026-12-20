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
int gpio_init_events(GpioHandle *gpio,
                     unsigned int pin)
{
    if (gpio_init(gpio, pin) != 0)
        return -1;

    if (gpiod_line_request_both_edges_events(
            gpio->line, "smart-room") < 0)
    {
        gpio_close(gpio);
        return -1;
    }

    return 0;
}

int gpio_get_event_fd(GpioHandle *gpio)
{
    if (gpio == NULL || gpio->line == NULL)
        return -1;

    return gpiod_line_event_get_fd(gpio->line);
}

int gpio_read_event(GpioHandle *gpio)
{
    struct gpiod_line_event event;

    if (gpio == NULL || gpio->line == NULL)
        return -1;

    if (gpiod_line_event_read(gpio->line, &event) < 0)
        return -1;

    if (event.event_type == GPIOD_LINE_EVENT_RISING_EDGE)
        return GPIO_EVENT_RISING;

    if (event.event_type == GPIOD_LINE_EVENT_FALLING_EDGE)
        return GPIO_EVENT_FALLING;

    return -1;
}