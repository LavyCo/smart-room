# Smart Room – Embedded Linux

**Current milestone: [v0.3.0](https://github.com/LavyCo/smart-room/tree/v0.3.0) · IPC resilience and PIR state synchronization**

Smart Room runs three C processes on a Raspberry Pi 5 with Buildroot. A PIR sensor controls two dimmable LEDs. A BME280 temperature sensor controls a relay-driven fan. The lighting and temperature loops run independently.

## Architecture

```mermaid
flowchart TD
    PIR["PIR · GPIO17"] --> M["motiond"]
    T["1 s synchronization timer"] --> M
    M -->|"Unix datagrams"| L["lightingd"]
    L --> P["RP1 PWM · channels 2 and 3"]
    P --> A["LED 1"]
    P --> B["LED 2"]
    S["BME280 · I2C"] --> D["temperatured"]
    D --> R["Relay · GPIO24"]
    R --> F["Fan"]
```

### Lighting and recovery

- **`motiond`** reports GPIO edges immediately. It also reads the current PIR level at startup and once per second using a periodic `timerfd`. This lets a restarted receiver recover the current state even when the sensor produces no new edge.
- **`lightingd`** binds the Linux abstract Unix datagram socket `@smart_room_motion` before initializing PWM. A second receiver fails before touching the LEDs. The kernel releases the address when the last reference to the socket closes. No socket file needs manual cleanup.
- **IPC** uses nonblocking one-byte messages. When delivery fails, the sender keeps monitoring the PIR. It logs changes in the error code and reports the next successful send. This confirms that sending resumed. Physical LED behavior is checked separately.

```mermaid
stateDiagram-v2
    [*] --> OFF
    OFF --> ON: Motion
    ON --> ON: First inactive report starts timer
    ON --> ON: Renewed motion cancels timer
    ON --> DIM: Inactivity timeout
    DIM --> ON: Motion
    DIM --> OFF: Dim duration elapsed
```

The receiver tracks the last PIR report separately from the three lighting states. It starts with an unknown PIR state and the lights off. Repeated inactive reports leave the running timer unchanged. An inactive report at startup leaves the lights off.

### Temperature and fan control

**`temperatured`** uses a periodic timer and two thresholds. At or above the high threshold it turns the fan on. At or below the low threshold it turns the fan off. Between thresholds it keeps the previous state to avoid rapid switching. If BME280 initialization or a reading fails, the daemon requests fan activation and retries sensor initialization on a later cycle.

All three processes use shared logging and signal handling. `SIGINT` and `SIGTERM` request an orderly shutdown. Recovery tests in v0.3.0 used manual restarts.

## Configuration

The configuration path depends on the build environment.

| Build Environment | Configuration Path |
|---|---|
| Local development | `config/smart_room.conf` |
| Buildroot package | `/etc/smart_room.conf` |

The `SMART_ROOM_SYSTEM_CONFIG` compile-time flag selects
the system-wide configuration path for Buildroot builds.

| Setting | Repository value | Effect |
|---|---:|---|
| `inactivity_timeout_sec` | 900 | Wait 15 minutes after the PIR becomes inactive before dimming |
| `dim_duration_sec` | 5 | Stay dimmed for 5 seconds before switching off |
| `dim_brightness_percent` | 20 | Set both LEDs to 20% while dimmed |
| `temperature_high` | 30 | Turn the fan on at 30 °C or above |
| `temperature_low` | 25 | Turn the fan off at 25 °C or below |
| `temperature_interval_sec` | 1 | Sample temperature every second |

For a short bench test, set `inactivity_timeout_sec=15` in the target's configuration before starting `lightingd`. With no further motion, expect dimming about 15 seconds after the inactive report and switch-off about 5 seconds later.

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
- `buildroot-external/` – Custom Buildroot package and external tree integration.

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

### Smart Room Buildroot Package

Smart Room is integrated into Buildroot 2026.08 using
the BR2_EXTERNAL mechanism and generic-package infrastructure.

The package builds and installs all three application daemons
using the Buildroot cross-compilation toolchain.

#### Dependencies

- libgpiod
- c-periphery
- i2c-tools

#### Package configuration

From the configured Buildroot directory:

```bash
make BR2_EXTERNAL="$HOME/smart-room/buildroot-external" menuconfig
```

Enable the package under:

```text
External options -> Smart Room -> smart-room
```

#### Build

```bash
make smart-room
make
```

#### Rebuild after local source changes

```bash
make smart-room-rebuild
make
```

#### Installed files

| File | Purpose |
|---|---|
| `/usr/bin/motiond` | PIR motion detection |
| `/usr/bin/lightingd` | Hardware PWM lighting control |
| `/usr/bin/temperatured` | Temperature and fan control |
| `/etc/smart_room.conf` | System configuration |

The current development package uses local source synchronization.
Git-based source retrieval is planned for release builds.

Package compilation, target installation and root filesystem
contents were verified on the development VM.

Boot validation of the packaged image and automatic process
startup remain pending.

## Build and run

### Linux VM

From the repository root, run the hardware-independent tests with GCC and Make.

```bash
make -B tests
./bin/test_timing
./bin/test_ipc
```

The IPC test uses `@smart_room_motion_test` so it can run independently of the application receiver.

### Cross-compile for Raspberry Pi 5

Use a Buildroot toolchain with libgpiod, C-Periphery and libi2c in its target sysroot. Adjust the toolchain prefix to match your build.

```bash
make -B CROSS_COMPILE="$HOME/rpi-buildroot-2026.08/output/host/bin/aarch64-linux-" \
    BIN_DIR=bin-arm all tests hardware-tests
```

Keep the ARM binaries in `bin-arm/` and the native test binaries in `bin/`. Copy the ARM binaries and configuration to the target, preserving the directory layout. The target needs the corresponding shared libraries and access to GPIO, PWM and I2C.

### Run on the target

Use a shell in the deployment directory. Stop any existing instances before starting the daemons. Run standalone hardware tests only while the corresponding hardware is free.

```sh
./bin-arm/test_ipc
./bin-arm/lightingd &
LIGHTING_PID=$!
./bin-arm/motiond &
MOTION_PID=$!
./bin-arm/temperatured &
TEMP_PID=$!
grep '@smart_room_motion$' /proc/net/unix
```

To stop the three processes from the same shell, use the PIDs saved at startup.

```sh
kill -TERM "$MOTION_PID" && wait "$MOTION_PID"
kill -TERM "$LIGHTING_PID" && wait "$LIGHTING_PID"
kill -TERM "$TEMP_PID" && wait "$TEMP_PID"
```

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

### IPC and fault injection in v0.3.0

The VM and Raspberry Pi 5 passed all seven IPC checks in [tests/test_ipc.c](tests/test_ipc.c). They cover initialization, rejection of a duplicate receiver, active and inactive messages, an empty nonblocking queue, an unavailable receiver and receiver restart after `SIGKILL` with the original sender.

| Raspberry Pi 5 scenario | Observation |
|---|---|
| Normal operation and repeated reports (SYNC-01/02) | The LEDs completed the ON → DIM → OFF cycle. Exact transition times were not measured. |
| Sender killed while lights were on (SYNC-03) | After manual restart, the sender reported inactivity. The LEDs dimmed and switched off without new motion. |
| Receiver killed while the PIR was active (SYNC-04) | The LEDs stayed on during the outage, briefly switched off at startup and came back on without a new motion edge. |
| Sender started first (SYNC-05–07) | One warning appeared during repeated identical failures. Once the receiver started, delivery resumed and the LEDs responded to the existing active state. |
| Receiver queue full before motion (SYNC-09A) | The sender reported `EAGAIN` and continued monitoring. Sending resumed after the receiver continued. The LEDs stayed off. |
| Orderly shutdown from OFF (SYNC-10) | Both lighting processes exited with status 0. GPIO17 was released, the socket disappeared after the receiver exited and both PWM channels were unexported. The temperature process remained running. |

### Known limitations

- **Delayed activation after suspension (SYNC-08 and SYNC-09B).** After `SIGSTOP` and `SIGCONT` of either lighting process, the LEDs sometimes turned on after motion had ended, then dimmed and switched off. The observations are consistent with queued GPIO events or IPC messages. Event age was not measured.
- **Hardware state during an outage.** Terminating a controller with `SIGKILL` can leave the LEDs or fan running until the controller restarts. A successful restart does not guarantee uninterrupted control.
- **PIR wiring.** A single digital reading cannot reliably distinguish a disconnected PIR from a valid stable signal. Physical PIR disconnection testing is pending.

## Milestones

| Tag | Change |
|---|---|
| v0.1.0 | Project foundation |
| v0.2.0 | GPIO, I2C and PWM hardware abstraction |
| v0.2.1 | RP1 hardware PWM using C-Periphery |
| v0.2.2 | Motion daemon and nonblocking Unix datagram IPC |
| v0.2.3 | Lighting daemon, dimming and timer cancellation |
| v0.2.4 | Temperature daemon, fan hysteresis and shared signal handling |
| v0.3.0 | Abstract socket, periodic PIR synchronization, duplicate filtering and IPC recovery logging |

## Planned work

- Integrate Monit with Buildroot for boot-time startup, process supervision and restart testing.
- Evaluate a heartbeat for detecting a stalled event loop while the process still exists.
- Implement the Dialog configuration interface.
- Complete hardware disconnection and recovery tests.
- Enable Git-based package source retrieval.
- Provide a reproducible Buildroot configuration.
- Validate the final standalone SD card image.

## Version Management

The project uses a single main branch, Git tags, and Semantic Versioning (MAJOR.MINOR.PATCH).

## Author

Lavy Cohen