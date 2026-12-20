#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <i2c/smbus.h>
#include <errno.h>
#include "i2c_hal.h"

int i2c_open(const char *device, uint8_t address)
{
    int fd = open(device, O_RDWR);

    if (fd < 0)
        return -1;

    if (ioctl(fd, I2C_SLAVE, address) < 0)
    {
        int saved_errno = errno;

        close(fd);
        errno = saved_errno;

        return -1;
    }

    return fd;
}

int i2c_read_byte(int fd, uint8_t reg)
{
    return i2c_smbus_read_byte_data(fd, reg);
}

int i2c_read_word(int fd, uint8_t reg)
{
    return i2c_smbus_read_word_data(fd, reg);
}

int i2c_write_byte(int fd, uint8_t reg,
                   uint8_t value)
{
    return i2c_smbus_write_byte_data(fd, reg, value);
}

int i2c_read_block(int fd, uint8_t reg,
                   uint8_t length, uint8_t *data)
{
    if (data == NULL || length == 0 || length > 32)
    {
        errno = EINVAL;
        return -1;
    }

    return i2c_smbus_read_i2c_block_data(
        fd, reg, length, data);
}

void i2c_close(int fd)
{
    if (fd >= 0)
        close(fd);
}