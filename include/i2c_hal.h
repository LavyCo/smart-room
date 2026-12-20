#ifndef I2C_HAL_H
#define I2C_HAL_H

#include <stdint.h>

#define I2C_BUS "/dev/i2c-1"

int i2c_open(const char *device, uint8_t address);

int i2c_read_byte(int fd, uint8_t reg);

int i2c_read_word(int fd, uint8_t reg);

int i2c_write_byte(int fd, uint8_t reg,
                   uint8_t value);

int i2c_read_block(int fd, uint8_t reg,
                   uint8_t length, uint8_t *data);

void i2c_close(int fd);

#endif