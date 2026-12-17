# Smart Room – Embedded Linux

## Overview

Smart Room is an embedded Linux application developed in C for Raspberry Pi 5, using Buildroot.

The system provides automated lighting and temperature-based fan control using physical sensors and actuators.

## System Architecture

The application is designed around three independent processes:

- `motiond` – Motion detection using a PIR sensor.
- `lightingd` – Lighting control and automatic dimming.
- `temperatured` – Temperature monitoring and fan control.

The architecture includes shared utilities, a Hardware Abstraction Layer (HAL), inter-process communication, and process supervision.

## Technologies

- C
- Embedded Linux
- Buildroot
- Raspberry Pi 5
- GPIO / libgpiod
- I2C / BME280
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

## Build

```bash
make
```

## Development Status

Current milestone: v0.1.0 – Project Foundation

- Initial application structure.
- Shared logging utilities.
- Configuration management.
- Timing utilities.
- Initial GPIO HAL implementation.
- Successful GPIO HAL cross-compilation and linking.

GPIO HAL runtime validation on Raspberry Pi is pending. Full system functionality is under development.

## Version Management

The project uses a single main branch, Git tags, and Semantic Versioning (MAJOR.MINOR.PATCH).

## Author

Lavy Cohen
