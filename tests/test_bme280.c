#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "bme280.h"

#define TEST_SAMPLES 30
#define SAMPLE_INTERVAL_SEC 1

int main(void)
{
    Bme280Handle sensor = { .fd = -1 };
    double temperature;
    int result = EXIT_FAILURE;

    if (bme280_init(&sensor) != 0)
    {
        perror("BME280 initialization failed");
        goto cleanup;
    }

    printf("BME280 initialized successfully\n");
    printf("Starting temperature monitoring\n");

    for (int i = 0; i < TEST_SAMPLES; i++)
    {
        if (bme280_read_temperature(
                &sensor, &temperature) != 0)
        {
            perror("Temperature read failed");
            goto cleanup;
        }

        printf("Sample %02d: %.2f C\n",
               i + 1, temperature);

        if (i < TEST_SAMPLES - 1)
            sleep(SAMPLE_INTERVAL_SEC);
    }

    result = EXIT_SUCCESS;

cleanup:
    bme280_close(&sensor);

    if (result == EXIT_SUCCESS)
        printf("BME280 test completed successfully\n");

    return result;
}