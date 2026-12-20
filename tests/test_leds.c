#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "gpio_hal.h"

int main(void)
{
    GpioHandle led1 = {0};
    GpioHandle led2 = {0};
    int result = EXIT_FAILURE;

    if (gpio_init_output(&led1, LED1_GPIO, 0) != 0)
    {
        perror("LED1 initialization failed");
        goto cleanup;
    }

    if (gpio_init_output(&led2, LED2_GPIO, 0) != 0)
    {
        perror("LED2 initialization failed");
        goto cleanup;
    }

    printf("LED1 ON\n");

    if (gpio_write(&led1, 1) != 0)
        goto cleanup;

    sleep(3);

    printf("LED2 ON\n");

    if (gpio_write(&led2, 1) != 0)
        goto cleanup;

    sleep(3);

    printf("Both LEDs OFF\n");

    if (gpio_write(&led1, 0) != 0)
        goto cleanup;

    if (gpio_write(&led2, 0) != 0)
        goto cleanup;

    result = EXIT_SUCCESS;

cleanup:
    gpio_write(&led1, 0);
    gpio_write(&led2, 0);

    gpio_close(&led2);
    gpio_close(&led1);

    if (result == EXIT_SUCCESS)
        printf("LED test completed\n");
    else
        fprintf(stderr, "LED test failed\n");

    return result;
}