
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "pwm_hal.h"

int main(void)
{
    PwmHandle led1 = {0};
    PwmHandle led2 = {0};
    int result = EXIT_FAILURE;

    if (pwm_hal_init(&led1, LED1_PWM_CHANNEL) != 0)
        goto cleanup;

    if (pwm_hal_init(&led2, LED2_PWM_CHANNEL) != 0)
        goto cleanup;

    printf("Test 1: Both LEDs 100%%\n");

    if (pwm_hal_set_brightness(&led1, 100) != 0 ||
        pwm_hal_set_brightness(&led2, 100) != 0)
        goto cleanup;

    sleep(3);

    printf("Test 2: LED1 100%%, LED2 20%%\n");

    if (pwm_hal_set_brightness(&led1, 100) != 0 ||
        pwm_hal_set_brightness(&led2, 20) != 0)
        goto cleanup;

    sleep(3);

    printf("Test 3: LED1 20%%, LED2 100%%\n");

    if (pwm_hal_set_brightness(&led1, 20) != 0 ||
        pwm_hal_set_brightness(&led2, 100) != 0)
        goto cleanup;

    sleep(3);

    printf("Test 4: Both LEDs 20%%\n");

    if (pwm_hal_set_brightness(&led1, 20) != 0 ||
        pwm_hal_set_brightness(&led2, 20) != 0)
        goto cleanup;

    sleep(3);

    printf("Test 5: Both LEDs OFF\n");

    if (pwm_hal_set_brightness(&led1, 0) != 0 ||
        pwm_hal_set_brightness(&led2, 0) != 0)
        goto cleanup;

    sleep(2);

    result = EXIT_SUCCESS;

cleanup:
    if (led1.handle != NULL)
    {
        if (pwm_hal_close(&led1) != 0)
            result = EXIT_FAILURE;
    }

    if (led2.handle != NULL)
    {
        if (pwm_hal_close(&led2) != 0)
            result = EXIT_FAILURE;
    }

    if (result == EXIT_SUCCESS)
        printf("Hardware PWM test completed successfully\n");
    else
        fprintf(stderr, "Hardware PWM test failed\n");

    return result;
}
