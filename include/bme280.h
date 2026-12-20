#ifndef BME280_H
#define BME280_H

#include <stdint.h>

#define BME280_ADDR    0x76
#define BME280_CHIP_ID 0x60

typedef struct {
    int fd;

    uint16_t dig_T1;
    int16_t dig_T2;
    int16_t dig_T3;

} Bme280Handle;

int bme280_init(Bme280Handle *sensor);

int bme280_read_temperature(Bme280Handle *sensor,
                            double *temperature);

void bme280_close(Bme280Handle *sensor);

#endif