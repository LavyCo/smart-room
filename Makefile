CC = $(CROSS_COMPILE)gcc
CFLAGS = -Wall -Wextra -Werror -g -Iinclude

BIN_DIR = bin
SRC_DIR = src
TEST_DIR = tests

COMMON_SRC = common/logger.c \
             common/config.c \
             common/timing.c \
             common/signals.c

COMMON_HDR = include/logger.h \
             include/config.h \
             include/timing.h \
             include/signals.h

GPIO_SRC = hal/gpio_hal.c
GPIO_HDR = include/gpio_hal.h

PWM_SRC = hal/pwm_hal.c
PWM_HDR = include/pwm_hal.h

I2C_SRC = hal/i2c_hal.c hal/bme280.c
I2C_HDR = include/i2c_hal.h include/bme280.h

IPC_SRC = common/ipc.c
IPC_HDR = include/ipc.h

STATE_SRC = common/runtime_state.c
STATE_HDR = include/runtime_state.h

CONTROL_SRC = common/control.c
CONTROL_HDR = include/control.h

TARGETS = $(BIN_DIR)/motiond \
          $(BIN_DIR)/lightingd \
          $(BIN_DIR)/temperatured \
          $(BIN_DIR)/smart-room-control

NATIVE_TESTS = $(BIN_DIR)/test_timing \
               $(BIN_DIR)/test_ipc \
               $(BIN_DIR)/test_runtime_state \
               $(BIN_DIR)/test_control

HARDWARE_TESTS = $(BIN_DIR)/test_gpio \
                 $(BIN_DIR)/test_pwm \
                 $(BIN_DIR)/test_pir \
                 $(BIN_DIR)/test_pir_events \
                 $(BIN_DIR)/test_bme280 \
				 $(BIN_DIR)/test_ipc_receiver

.PHONY: all tests hardware-tests clean

all: $(TARGETS)

tests: $(NATIVE_TESTS)

hardware-tests: $(HARDWARE_TESTS)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(BIN_DIR)/%: $(SRC_DIR)/%.c $(COMMON_SRC) $(COMMON_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(COMMON_SRC) -o $@
$(BIN_DIR)/motiond: $(SRC_DIR)/motiond/motiond.c $(COMMON_SRC) $(COMMON_HDR) $(GPIO_SRC) $(GPIO_HDR) $(IPC_SRC) $(IPC_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(COMMON_SRC) $(GPIO_SRC) $(IPC_SRC) -o $@ -lgpiod

$(BIN_DIR)/lightingd: $(SRC_DIR)/lightingd/lightingd.c \
	$(COMMON_SRC) $(COMMON_HDR) \
	$(PWM_SRC) $(PWM_HDR) \
	$(IPC_SRC) $(IPC_HDR) \
	$(STATE_SRC) $(STATE_HDR) \
	$(CONTROL_SRC) $(CONTROL_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(COMMON_SRC) $(PWM_SRC) $(IPC_SRC) $(STATE_SRC) $(CONTROL_SRC) -o $@ -lperiphery

$(BIN_DIR)/temperatured: $(SRC_DIR)/temperatured/temperatured.c \
	$(COMMON_SRC) $(COMMON_HDR) \
	$(GPIO_SRC) $(GPIO_HDR) \
	$(I2C_SRC) $(I2C_HDR) \
	$(STATE_SRC) $(STATE_HDR) \
	$(CONTROL_SRC) $(CONTROL_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(COMMON_SRC) $(GPIO_SRC) $(I2C_SRC) $(STATE_SRC) $(CONTROL_SRC) -o $@ -lgpiod -li2c

$(BIN_DIR)/smart-room-control: $(SRC_DIR)/smart-room-control/smart-room-control.c \
	$(CONTROL_SRC) $(CONTROL_HDR) \
	common/timing.c include/timing.h | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(CONTROL_SRC) common/timing.c -o $@

$(BIN_DIR)/test_timing: $(TEST_DIR)/test_timing.c common/timing.c include/timing.h | $(BIN_DIR)
	$(CC) $(CFLAGS) $< common/timing.c -o $@

$(BIN_DIR)/test_runtime_state: $(TEST_DIR)/test_runtime_state.c \
	$(STATE_SRC) $(STATE_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(STATE_SRC) -o $@

$(BIN_DIR)/test_control: $(TEST_DIR)/test_control.c \
	$(CONTROL_SRC) $(CONTROL_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(CONTROL_SRC) -o $@

$(BIN_DIR)/test_ipc: CFLAGS += -DIPC_SOCKET_NAME='"smart_room_motion_test"'
$(BIN_DIR)/test_ipc: $(TEST_DIR)/test_ipc.c $(IPC_SRC) $(IPC_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(IPC_SRC) -o $@

$(BIN_DIR)/test_ipc_receiver: $(TEST_DIR)/test_ipc_receiver.c $(IPC_SRC) $(IPC_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(IPC_SRC) -o $@

$(BIN_DIR)/test_gpio: $(TEST_DIR)/test_gpio.c $(GPIO_SRC) $(GPIO_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(GPIO_SRC) -o $@ -lgpiod

$(BIN_DIR)/test_pwm: $(TEST_DIR)/test_pwm.c $(PWM_SRC) $(PWM_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(PWM_SRC) -o $@ -lperiphery

$(BIN_DIR)/test_pir: $(TEST_DIR)/test_pir.c $(GPIO_SRC) $(GPIO_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(GPIO_SRC) -o $@ -lgpiod

$(BIN_DIR)/test_pir_events: $(TEST_DIR)/test_pir_events.c $(GPIO_SRC) $(GPIO_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(GPIO_SRC) -o $@ -lgpiod

$(BIN_DIR)/test_bme280: $(TEST_DIR)/test_bme280.c $(I2C_SRC) $(I2C_HDR) | $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(I2C_SRC) -o $@ -li2c

clean:
	rm -f $(TARGETS) $(NATIVE_TESTS) $(HARDWARE_TESTS)