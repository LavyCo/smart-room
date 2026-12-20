#include <stddef.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>

#include "i2c_hal.h"
#include "bme280.h"

#define ID_REG        0xD0
#define CTRL_HUM_REG  0xF2
#define STATUS_REG    0xF3
#define CTRL_MEAS_REG 0xF4
#define TEMP_MSB_REG  0xFA

#define DIG_T1_REG    0x88
#define DIG_T2_REG    0x8A
#define DIG_T3_REG    0x8C

#define STATUS_MEASURING 0x08
#define STATUS_IM_UPDATE 0x01
#define MAX_WAIT_MS      100

static int wait_ready(int fd, int mask)
{
    int status;

    for (int i = 0; i < MAX_WAIT_MS; i++)
    {
        status = i2c_read_byte(fd, STATUS_REG);

        if (status < 0)
            return -1;

        if (!(status & mask))
            return 0;

        usleep(1000);
    }

    errno = ETIMEDOUT;
    return -1;
}

static int read_calibration(Bme280Handle *sensor)
{
    int t1, t2, t3;

    t1 = i2c_read_word(sensor->fd, DIG_T1_REG);
    t2 = i2c_read_word(sensor->fd, DIG_T2_REG);
    t3 = i2c_read_word(sensor->fd, DIG_T3_REG);

    if (t1 < 0 || t2 < 0 || t3 < 0)
        return -1;

    sensor->dig_T1 = (uint16_t)t1;
    sensor->dig_T2 = (int16_t)t2;
    sensor->dig_T3 = (int16_t)t3;

    return 0;
}

static int start_measurement(Bme280Handle *sensor)
{
    if (i2c_write_byte(sensor->fd,
                       CTRL_HUM_REG, 0x00) < 0)
        return -1;

    if (i2c_write_byte(sensor->fd,
                       CTRL_MEAS_REG, 0x21) < 0)
        return -1;

    usleep(10000);

    return wait_ready(sensor->fd, STATUS_MEASURING);
}

static int read_raw_temperature(Bme280Handle *sensor,
                                int32_t *adc_T)
{
    uint8_t data[3];
    int ret;

    ret = i2c_read_block(sensor->fd,
                         TEMP_MSB_REG, 3, data);

    if (ret != 3)
    {
        if (ret >= 0)
            errno = EIO;

        return -1;
    }

    *adc_T = ((int32_t)data[0] << 12) |
             ((int32_t)data[1] << 4) |
             ((int32_t)data[2] >> 4);

    if (*adc_T == 0x80000)
    {
        errno = EIO;
        return -1;
    }

    return 0;
}

static double compensate_temperature(
    Bme280Handle *sensor, int32_t adc_T)
{
    int64_t var1, var2, t_fine, T;

    var1 = (((adc_T >> 3) -
             ((int64_t)sensor->dig_T1 << 1)) *
             sensor->dig_T2) >> 11;

    var2 = (adc_T >> 4) -
           (int64_t)sensor->dig_T1;

    var2 = (((var2 * var2) >> 12) *
             sensor->dig_T3) >> 14;

    t_fine = var1 + var2;

    T = (t_fine * 5 + 128) >> 8;

    return T / 100.0;
}

int bme280_init(Bme280Handle *sensor)
{
    int id;

    if (sensor == NULL)
    {
        errno = EINVAL;
        return -1;
    }

    sensor->fd = i2c_open(I2C_BUS, BME280_ADDR);

    if (sensor->fd < 0)
        return -1;

    id = i2c_read_byte(sensor->fd, ID_REG);

    if (id < 0)
        goto error;

    if (id != BME280_CHIP_ID)
    {
        errno = ENODEV;
        goto error;
    }

    if (wait_ready(sensor->fd, STATUS_IM_UPDATE) < 0)
        goto error;

    if (read_calibration(sensor) < 0)
        goto error;

    return 0;

error:
    {
        int saved_errno = errno;

        bme280_close(sensor);
        errno = saved_errno;
    }

    return -1;
}

int bme280_read_temperature(Bme280Handle *sensor,
                            double *temperature)
{
    int32_t adc_T;

    if (sensor == NULL || temperature == NULL ||
        sensor->fd < 0)
    {
        errno = EINVAL;
        return -1;
    }

    if (start_measurement(sensor) < 0)
        return -1;

    if (read_raw_temperature(sensor, &adc_T) < 0)
        return -1;

    *temperature = compensate_temperature(sensor, adc_T);

    return 0;
}

void bme280_close(Bme280Handle *sensor)
{
    if (sensor == NULL)
        return;

    i2c_close(sensor->fd);
    sensor->fd = -1;
}