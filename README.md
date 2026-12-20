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
- Software PWM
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
- `Makefile` – Build configuration.

## Hardware Abstraction Layer

- GPIO input and output.
- GPIO edge-event monitoring using epoll.
- LED control and software PWM.
- PIR motion detection.
- Relay and fan control.
- I2C communication using SMBus.
- BME280 initialization, calibration and temperature measurement.

## Build

### Native Build

```bash
make clean
make
make tests
```

### Cross Compilation – Raspberry Pi 5

```bash
make clean

make CROSS_COMPILE=$HOME/rpi-buildroot-2026.08/output/host/bin/aarch64-linux- all tests hardware-tests
```

## Validation

| Test | Platform | Result |
|---|---|---|
| Timing utilities | Linux VM | PASS |
| GPIO and relay control | Raspberry Pi 5 | PASS |
| LED control | Raspberry Pi 5 | PASS |
| Software PWM | Raspberry Pi 5 | PASS |
| PIR motion detection | Raspberry Pi 5 | PASS |
| PIR events with epoll | Raspberry Pi 5 | PASS |
| BME280 temperature measurement | Raspberry Pi 5 | PASS |
| Native compilation | Linux VM | PASS |
| ARM64 cross-compilation | Buildroot Toolchain | PASS |

## Development Status

Current milestone: **v0.2.0 – Hardware Abstraction Layer**

Completed:

- Initial application structure.
- Shared logging, configuration and timing utilities.
- GPIO, PWM and I2C HAL implementations.
- BME280 temperature measurement.
- Individual hardware functional tests.
- Native and ARM64 cross-compilation using Makefile.

Next milestone:

- Application process implementation.
- Inter-process communication.
- Automatic lighting and temperature-based fan control.
- Process supervision using Monit.
- Configuration interface using Dialog.
- Full system integration and validation.

## Version Management

The project uses a single main branch, Git tags, and Semantic Versioning (MAJOR.MINOR.PATCH).

## Author

Lavy Cohen