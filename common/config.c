#include <stdio.h>
#include <string.h>
#include <math.h>
#include "config.h"

int config_load(const char *path, SmartRoomConfig *config)
{
    FILE *file;
    char line[256];

    if (path == NULL || config == NULL)
        return -1;

    memset(config, 0, sizeof(*config));

    file = fopen(path, "r");

    if (file == NULL)
        return -1;

    while (fgets(line, sizeof(line), file) != NULL)
    {
        if (line[0] == '#' || line[0] == '\n')
            continue;

        if (sscanf(line, "inactivity_timeout_sec=%d",
                   &config->inactivity_timeout_sec) == 1)
            continue;

        if (sscanf(line, "dim_duration_sec=%d",
                   &config->dim_duration_sec) == 1)
            continue;

        if (sscanf(line, "dim_brightness_percent=%d",
                   &config->dim_brightness_percent) == 1)
            continue;

        if (sscanf(line, "temperature_high=%lf",
                   &config->temperature_high) == 1)
            continue;

        if (sscanf(line, "temperature_low=%lf",
                   &config->temperature_low) == 1)
            continue;

        if (sscanf(line, "temperature_interval_sec=%d",
                   &config->temperature_interval_sec) == 1)
            continue;

        fclose(file);
        return -1;
    }

    if (ferror(file))
    {
        fclose(file);
        return -1;
    }

    fclose(file);

    if (config->inactivity_timeout_sec <= 0 ||
        config->dim_duration_sec <= 0 ||
        config->dim_brightness_percent <= 0 ||
        config->dim_brightness_percent >= 100 ||
        config->temperature_interval_sec <= 0 ||
        !isfinite(config->temperature_high) ||
        !isfinite(config->temperature_low) ||
        config->temperature_low >= config->temperature_high)
    {
        return -1;
    }

    return 0;
}