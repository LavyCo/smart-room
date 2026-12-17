#include <stdio.h>
#include "gpio_hal.h"

int main(void)
{
    GpioHandle gpio = {0};

    gpio_close(&gpio);

    printf("GPIO HAL linked successfully\n");

    return 0;
}