#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "gpio_hal.h"

int main(void)
{
    GpioHandle pir = {0};
    int current_state;
    int previous_state = -1;

    if (gpio_init_input(&pir, PIR_GPIO) != 0)
    {
        perror("PIR initialization failed");
        return EXIT_FAILURE;
    }

    printf("PIR sensor initialized\n");
    printf("Monitoring motion for 60 seconds\n");

    for (int i = 0; i < 60; i++)
    {
        current_state = gpio_read(&pir);

        if (current_state < 0)
        {
            perror("PIR read failed");
            gpio_close(&pir);
            return EXIT_FAILURE;
        }

        if (current_state != previous_state)
        {
            if (current_state == 1)
                printf("Motion detected\n");
            else
                printf("No motion\n");

            previous_state = current_state;
        }

        sleep(1);
    }

    gpio_close(&pir);

    printf("PIR test completed successfully\n");

    return EXIT_SUCCESS;
}