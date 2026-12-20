#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "gpio_hal.h"

int main(void)
{
    GpioHandle gpio = {0};

    if (gpio_init_output(&gpio, RELAY_GPIO, 0) != 0)
    {
        perror("GPIO initialization failed");
        return EXIT_FAILURE;
    }

    printf("Relay initialized\n");

    printf("Fan ON\n");

    if (gpio_write(&gpio, 1) != 0)
    {
        perror("GPIO write failed");
        gpio_close(&gpio);
        return EXIT_FAILURE;
    }

    sleep(5);

    printf("Fan OFF\n");

    if (gpio_write(&gpio, 0) != 0)
    {
        perror("GPIO write failed");
        gpio_close(&gpio);
        return EXIT_FAILURE;
    }

    gpio_close(&gpio);

    printf("GPIO HAL test completed\n");

    return EXIT_SUCCESS;
}