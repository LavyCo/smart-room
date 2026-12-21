
# Smart Room – Embedded Linux

## Overview

Smart Room is an embedded Linux application developed in C for Raspberry Pi 5, using Buildroot.

The system provides automated lighting and temperature-based fan control using physical sensors and actuators.

## System Architecture

The application is designed around three independent processes:

- `motiond` – Motion detection using a PIR sensor.
- `lightingd` – Lighting control and automatic dimming.
- `temperatured` – Temperature monitoring and fan control.

The planned architecture includes shared utilities, a Hardware Abstraction Layer (HAL), inter-process communication, and process supervision.

## Technologies

- C
- Embedded Linux
- Buildroot
- Raspberry Pi 5
- GPIO / libgpiod
- I2C / SMBus
- BME280
- Hardware PWM / C-Periphery 2.4.3
- Device Tree Overlay
- UNIX Domain Sockets
- epoll / timerfd
- Monit
- Dialog

## Project Structure

- `src/` – Application processes.
- `common/` – Shared utilities.
- `hal/` – Hardware abstraction layer.
- `include/` – Header files.
- `config/` – Configuration files.
- `scripts/` – System and deployment scripts.
- `tests/` – Test programs.
- `overlays/` – Device Tree Overlay source files.
- `Makefile` – Build configuration.

## Hardware Mapping

| Component | BCM GPIO | Physical Pin | Interface |
|---|---|---|---|
| LED1 | 18 | 12 | PWM Channel 2 |
| LED2 | 19 | 35 | PWM Channel 3 |
| PIR | 17 | 11 | GPIO Input |
| Relay | 24 | 18 | GPIO Output |
| BME280 SDA | 2 | 3 | I2C |
| BME280 SCL | 3 | 5 | I2C |

BME280 configuration:

- Device: `/dev/i2c-1`
- I2C address: `0x76`

## Hardware Abstraction Layer

- GPIO input and output using libgpiod.
- GPIO edge-event monitoring using epoll.
- Hardware PWM using C-Periphery.
- Independent LED brightness control.
- PIR motion detection.
- Relay and fan control.
- I2C communication using SMBus.
- BME280 initialization, calibration and temperature measurement.

### Hardware PWM

The previous software PWM implementation was replaced with the Raspberry Pi 5 RP1 hardware PWM controller.

- Controller: `/sys/class/pwm/pwmchip0`
- Frequency: 1000 Hz
- Period: 1000000 ns
- Brightness range: 0–100%
- LED1: Channel 2
- LED2: Channel 3

The hardware controller generates the PWM signal independently, without a software timing loop.

## Buildroot Integration

The following configuration enables hardware PWM support:

- `CONFIG_PWM=y`
- `CONFIG_PWM_RP1=y`
- `CONFIG_PINCTRL_RP1=y`
- `BR2_PACKAGE_C_PERIPHERY=y`

The custom Device Tree Overlay enables the RP1 PWM controller and configures GPIO18 and GPIO19 for PWM operation.

Overlay source:

`overlays/smart-room-pwm-overlay.dts`

Boot configuration:

```ini
dtoverlay=smart-room-pwm
```

The Buildroot board configuration and post-image script were updated to compile the overlay and include it in the boot partition automatically.

## Build

### Native Build

```bash
make clean
make all tests
./bin/test_timing
```

### Cross Compilation – Raspberry Pi 5

```bash
make clean

make CROSS_COMPILE=$HOME/rpi-buildroot-2026.08/output/host/bin/aarch64-linux- all tests hardware-tests
```

Hardware tests require the Raspberry Pi 5 target and its configured hardware interfaces.

## Validation

| Test | Platform | Result |
|---|---|---|
| Timing utilities | Linux VM | PASS |
| GPIO and relay control | Raspberry Pi 5 | PASS |
| PIR motion detection | Raspberry Pi 5 | PASS |
| PIR events with epoll | Raspberry Pi 5 | PASS |
| BME280 temperature measurement | Raspberry Pi 5 | PASS |
| Hardware PWM using Sysfs | Raspberry Pi 5 | PASS |
| Hardware PWM using C-Periphery | Raspberry Pi 5 | PASS |
| Independent LED brightness control | Raspberry Pi 5 | PASS |
| Native compilation | Linux VM | PASS |
| ARM64 cross-compilation | Buildroot Toolchain | PASS |
| Buildroot image generation | Linux VM | PASS |
| Boot partition content verification | Linux VM | PASS |

### Hardware PWM Test

| Test | LED1 | LED2 | Result |
|---|---|---|---|
| 1 | 100% | 100% | PASS |
| 2 | 100% | 20% | PASS |
| 3 | 20% | 100% | PASS |
| 4 | 20% | 20% | PASS |
| 5 | OFF | OFF | PASS |

All five functional PWM tests completed successfully with exit code 0.

## Development Status

Current milestone: **v0.2.1 – Hardware PWM Integration**

Completed:

- Initial application structure.
- Shared logging, configuration and timing utilities.
- GPIO, PWM and I2C HAL implementations.
- BME280 temperature measurement.
- Hardware PWM integration using C-Periphery.
- Custom Device Tree Overlay.
- Buildroot integration.
- Individual hardware functional tests.
- Native and ARM64 cross-compilation using Makefile.

Next milestone:

- Application process implementation.
- Inter-process communication.
- Automatic lighting and temperature-based fan control.
- Process supervision using Monit.
- Configuration interface using Dialog.
- Full system integration and validation.

## v0.2.2 - Motion Daemon & IPC Integration

### Implemented Features

- Motion daemon using GPIO edge events and epoll.
- UNIX Domain Socket IPC using SOCK_DGRAM.
- Non-blocking IPC communication.
- SIGINT and SIGTERM handling.
- Independent operation when the IPC receiver is unavailable.
- Updated Makefile and IPC test programs.

### Validation

- Native IPC unit tests: 5/5 PASS.
- ARM64 cross-compilation: PASS.
- Raspberry Pi PIR event detection: PASS.
- IPC communication between two processes: PASS.
- Operation without an IPC receiver: PASS.
- Graceful shutdown of both test processes: PASS.

### Pending Implementation

- Lighting daemon (lightingd).
- Temperature daemon (temperatured).
- Initial state synchronization and crash recovery.
- Direct SIGTERM validation for motiond.
- Monit and Dialog integration.
- Buildroot application package integration.

## v0.2.3 – Lighting Daemon Integration

### Implemented

- Modular lighting daemon with centralized resource management.
- IPC communication between motiond and lightingd using Unix Domain Sockets.
- Event-driven architecture using epoll and timerfd.
- Hardware PWM control of two LEDs using C-Periphery.
- Three lighting states: OFF, ON and DIM.
- Configurable inactivity timeout, dim duration and brightness.
- Timer cancellation and brightness restoration upon renewed motion.
- Graceful shutdown using SIGINT and SIGTERM.

### Validation

Tested on Raspberry Pi 5:

- Successful ARM64 cross-compilation.
- Motion detection and LED activation.
- Full ON → DIM → OFF lighting cycle.
- Motion detection during full brightness and dimming.
- Independent operation of lightingd after stopping motiond.
- Process termination and IPC socket removal.

### Pending

- Initial motion state synchronization and crash recovery.
- Temperature daemon and fan control integration.
- Monit process supervision.
- Dialog configuration interface.
- Buildroot application package integration.


## Version Management

The project uses a single main branch, Git tags, and Semantic Versioning (MAJOR.MINOR.PATCH).

## Author

Lavy Cohen
