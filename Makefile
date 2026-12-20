CC = $(CROSS_COMPILE)gcc
CFLAGS = -Wall -Wextra -Werror -g -Iinclude

BIN_DIR = bin
SRC_DIR = src
TEST_DIR = tests

COMMON_SRC = common/logger.c common/config.c common/timing.c
COMMON_HDR = include/logger.h include/config.h include/timing.h

GPIO_SRC = hal/gpio_hal.c
GPIO_HDR = include/gpio_hal.h

PWM_SRC = hal/pwm_hal.c
PWM_HDR = include/pwm_hal.h

I2C_SRC = hal/i2c_hal.c hal/bme280.c
I2C_HDR = include/i2c_hal.h include/bme280.h

TARGETS = $(BIN_DIR)/motiond \
          $(BIN_DIR)/lightingd \
          $(BIN_DIR)/temperatured

NATIVE_TESTS = $(BIN_DIR)/test_timing

HARDWARE_TESTS = $(BIN_DIR)/test_gpio \
                 $(BIN_DIR)/test_leds \
                 $(BIN_DIR)/test_pwm \
                 $(BIN_DIR)/test_pir \
                 $(BIN_DIR)/test_pir_events \
                 $(BIN_DIR)/test_bme280

.PHONY: all tests hardware-tests clean

all: $(TARGETS)

tests: $(NATIVE_TESTS)

hardware-tests: $(HARDWARE_TESTS)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(BIN_DIR)/%: $(SRC_DIR)/%.c $(COMMON_SRC) $(COMMON_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(COMMON_SRC) -o $@

$(BIN_DIR)/test_timing: $(TEST_DIR)/test_timing.c common/timing.c include/timing.h | $(BIN_DIR)
	$(CC) $(CFLAGS) $< common/timing.c -o $@

$(BIN_DIR)/test_gpio: $(TEST_DIR)/test_gpio.c $(GPIO_SRC) $(GPIO_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(GPIO_SRC) -o $@ -lgpiod

$(BIN_DIR)/test_leds: $(TEST_DIR)/test_leds.c $(GPIO_SRC) $(GPIO_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(GPIO_SRC) -o $@ -lgpiod

$(BIN_DIR)/test_pwm: $(TEST_DIR)/test_pwm.c $(GPIO_SRC) $(GPIO_HDR) $(PWM_SRC) $(PWM_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(GPIO_SRC) $(PWM_SRC) -o $@ -lgpiod

$(BIN_DIR)/test_pir: $(TEST_DIR)/test_pir.c $(GPIO_SRC) $(GPIO_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(GPIO_SRC) -o $@ -lgpiod

$(BIN_DIR)/test_pir_events: $(TEST_DIR)/test_pir_events.c $(GPIO_SRC) $(GPIO_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(GPIO_SRC) -o $@ -lgpiod

$(BIN_DIR)/test_bme280: $(TEST_DIR)/test_bme280.c $(I2C_SRC) $(I2C_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(I2C_SRC) -o $@ -li2c

clean:
	rm -f $(TARGETS) $(NATIVE_TESTS) $(HARDWARE_TESTS)