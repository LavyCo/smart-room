#include <stdio.h>
#include "logger.h"
#include "config.h"

int main(void)
{
    SmartRoomConfig config;

    logger_init("lightingd");
    logger_info("lightingd started");

    if (config_load("config/smart_room.conf", &config) != 0)
    {
        logger_error("Failed to load configuration");
        logger_close();
        return 1;
    }

    logger_info("Configuration loaded successfully");

    printf("Inactivity timeout: %d sec\n",
           config.inactivity_timeout_sec);

    printf("Dim duration: %d sec\n",
           config.dim_duration_sec);

    printf("Dim brightness: %d%%\n",
           config.dim_brightness_percent);

    printf("Temperature high: %.2f C\n",
           config.temperature_high);

    printf("Temperature low: %.2f C\n",
           config.temperature_low);

    printf("Temperature interval: %d sec\n",
           config.temperature_interval_sec);

    logger_close();

    return 0;
}