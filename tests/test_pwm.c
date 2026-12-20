#include <stdio.h>
#include <stdlib.h>
#include "pwm_hal.h"

static int test_led(unsigned int pin)
{
    GpioHandle led = {0};
    int result = -1;

    if (gpio_init_output(&led, pin, 0) != 0)
    {
        perror("LED initialization failed");
        return -1;
    }

    printf("GPIO%u: Brightness 100%%\n", pin);

    if (pwm_run(&led, 100, 3000) != 0)
        goto cleanup;

    printf("GPIO%u: Brightness 20%%\n", pin);

    if (pwm_run(&led, 20, 5000) != 0)
        goto cleanup;

    printf("GPIO%u: Brightness 0%%\n", pin);

    if (pwm_run(&led, 0, 2000) != 0)
        goto cleanup;

    result = 0;

cleanup:
    gpio_write(&led, 0);
    gpio_close(&led);

    return result;
}

int main(void)
{
    if (test_led(LED1_GPIO) != 0)
        return EXIT_FAILURE;

    if (test_led(LED2_GPIO) != 0)
        return EXIT_FAILURE;

    printf("PWM test completed successfully\n");

    return EXIT_SUCCESS;
}