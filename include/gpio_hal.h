#ifndef GPIO_HAL_H
#define GPIO_HAL_H

#define GPIO_CHIP "/dev/gpiochip0"

#define LED1_GPIO 18
#define LED2_GPIO 23
#define PIR_GPIO 17
#define RELAY_GPIO 24

typedef struct {
    struct gpiod_chip *chip;
    struct gpiod_line *line;
} GpioHandle;

int gpio_init_output(GpioHandle *gpio,
                     unsigned int pin,
                     int initial_value);

int gpio_init_input(GpioHandle *gpio,
                    unsigned int pin);

int gpio_write(GpioHandle *gpio, int value);
int gpio_read(GpioHandle *gpio);

void gpio_close(GpioHandle *gpio);

#endif