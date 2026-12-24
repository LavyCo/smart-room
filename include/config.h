#ifndef CONFIG_H
#define CONFIG_H

#ifdef SMART_ROOM_SYSTEM_CONFIG
#define CONFIG_PATH "/etc/smart_room.conf"
#else
#define CONFIG_PATH "config/smart_room.conf"
#endif
typedef struct {
    int inactivity_timeout_sec;
    int dim_duration_sec;
    int dim_brightness_percent;

    double temperature_high;
    double temperature_low;
    int temperature_interval_sec;
} SmartRoomConfig;

int config_load(const char *path, SmartRoomConfig *config);

#endif