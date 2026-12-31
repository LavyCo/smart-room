# Smart Room – Embedded Linux v1.0.0

**Raspberry Pi 5 · Buildroot 2026.08 · Clean boot validated 30 December 2026**

**Final project release** · [Application source v1.0.0](https://github.com/LavyCo/smart-room/tree/v1.0.0) · [Buildroot patch v1.0.0](https://github.com/LavyCo/smart-room-buildroot-patch/tree/v1.0.0) · [Performance measurements](#performance-measurements)

Smart Room runs three C processes on a Raspberry Pi 5 with Buildroot. A PIR sensor controls two dimmable LEDs. A BME280 temperature sensor controls a relay-driven fan. The lighting and temperature loops run independently.

The terminal menu opens on the serial console at boot. Exit returns to the login prompt while Monit continues supervising the three processes. [Open the interface](#using-the-terminal-interface) · [Build the image](#package-configuration) · [Check service health](#startup-and-recovery)

This repository contains the application source, tests and configuration. The [Buildroot patch and installation guide](https://github.com/LavyCo/smart-room-buildroot-patch) provide the board integration and boot setup.

## Architecture

```mermaid
flowchart TD
    I["BusyBox init · rcS"] --> X["S99monit"]
    X --> W["Monit 5.35.2"]
    W -. supervises .-> L
    W -. supervises .-> M
    W -. supervises .-> D
    PIR["PIR · GPIO17"] --> M["motiond"]
    T["1 s synchronization timer"] --> M
    M -->|"Unix datagrams"| L["lightingd"]
    L --> P["RP1 PWM · channels 2 and 3"]
    P --> A["LED 1"]
    P --> B["LED 2"]
    S["BME280 · I2C"] --> D["temperatured"]
    D --> R["Relay · GPIO24"]
    R --> F["Fan"]
    I --> U["Serial menu · Dialog"]
    U --> C["smart-room-control"]
    C -->|lighting.control| L
    C -->|temperature.control| D
```

### Automatic lighting and recovery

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

**`temperatured`** samples periodically and applies two thresholds in AUTO mode. At or above the high threshold it turns the fan on. At or below the low threshold it turns the fan off. Between thresholds it keeps the previous state to avoid rapid switching. If BME280 initialization or a reading fails, the daemon requests fan activation and retries sensor initialization on a later cycle.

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
| `inactivity_timeout_sec` | 15 | Wait 15 seconds after the PIR becomes inactive before dimming |
| `dim_duration_sec` | 5 | Stay dimmed for 5 seconds before switching off |
| `dim_brightness_percent` | 20 | Set both LEDs to 20% while dimmed |
| `temperature_high` | 30 | Turn the fan on at 30 °C or above |
| `temperature_low` | 25 | Turn the fan off at 25 °C or below |
| `temperature_interval_sec` | 1 | Sample temperature every second |

The checked-in timeout is set for demonstrations. The 15 seconds start when the PIR reports inactivity. The LEDs switch off 5 seconds after dimming if no new motion arrives. For a 15-minute delay, use `900`. The daemons read these settings at startup.

## Using the terminal interface

Connect the USB-to-UART adapter and open Minicom on the host **before powering on the Pi**. Use an 80 × 24 or larger terminal, 115200 baud, 8N1 and no flow control. Adjust the device path if needed.

```sh
sudo minicom -D /dev/ttyUSB0 -b 115200
```

BusyBox init launches the menu once on `ttyAMA0` with `TERM=vt100`. This course demo allows control before login. Restrict physical access to the serial console.

### Reopen the menu after Exit

Select **Exit** to reach the login prompt. Log in as root on the Pi and run:

```sh
/usr/bin/smart-room-ui
```

The controllers continue running under Monit while the menu is closed.

### Try the menus on a Linux VM

From the repository root, use a private configuration copy. The script saves changes to that copy and skips service restarts. Missing Monit or sensor data is expected on the VM.

```sh
(
    set -e
    demo=$(mktemp -d)
    trap 'rm -rf "$demo"' EXIT
    cp config/smart_room.conf "$demo/settings.conf"
    SMART_ROOM_CONFIG="$demo/settings.conf" \
    SMART_ROOM_DIALOGRC="$PWD/config/smart_room.dialogrc" \
        sh scripts/smart-room-ctl
    cat "$demo/settings.conf"
)
```

### Control the devices on the Pi

**Manual Control** sets both LEDs together from 0 to 100% in steps of 10 or requests fan ON/OFF. **Automatic Mode** returns each controller to AUTO independently. These commands leave `/etc/smart_room.conf` unchanged. Each controller starts in AUTO after a restart.

The same commands are available from a root shell. The last two commands restore automatic operation.

```sh
smart-room-control lighting 70
smart-room-control fan on
smart-room-control fan off
smart-room-control lighting auto
smart-room-control fan auto
```

- **Lighting.** Manual brightness cancels the countdown. PIR reports still update the display. When switching back to AUTO, a fresh active report (at most three seconds old) turns the lights fully on. Inactive or stale input leaves them off until motion is reported.
- **Fan.** A sensor fault forces an ON command and blocks manual OFF. After sensor recovery, the previous manual choice can take effect again.
- **Communication.** The client sends a four-byte request over a local Unix datagram socket and waits up to two seconds for a four-byte reply carrying the protocol version, result, mode and value. The daemons handle requests through `epoll` on `/run/smart-room/lighting.control` and `/run/smart-room/temperature.control`. Each daemon retains ownership of its hardware.

### Save settings on the Pi

Use the settings menus to change persistent defaults. The packaged daemons read `/etc/smart_room.conf`.

| Menu | Choices | Service restarted on Save |
|---|---|---|
| Lighting Settings | Inactivity 1–60 seconds or 1–15 minutes, dim duration 1–15 seconds, brightness 10–90% in steps of 10 | `lightingd` |
| Temperature Settings | 10–40 °C in 0.5 °C steps, low strictly below high, sampling every 1–60 seconds | `temperatured` |

**Apply Changes → Save** validates the complete candidate, replaces the file atomically and requests one restart through Monit. The UI checks the new PID, executable and monitoring status. Saving unchanged values or discarding edits leaves the services running. Restarting a controller briefly interrupts its output control.

If verification fails, the script checks for external edits before attempting to restore the previous file. A restored file alone cannot confirm service recovery. If `/etc/smart_room.conf.apply/` remains, inspect its backup, the active file, Monit status and logs before retrying. The directory also prevents overlapping UI saves.

### Monitor lighting and temperature

**System Status → Refresh** reads Monit and two independent snapshots. The display updates on demand. A failure in one controller leaves the other column available. Each column shows its own `mode` (`AUTO` or `MANUAL`).

`lightingd` publishes `/run/smart-room/lighting.state` atomically. It records the light state, commanded brightness, last PIR value, report time, publication time and PID. The UI checks the executable, PID and field consistency. A snapshot older than three seconds is stale. If only the PIR report is older than three seconds, the UI shows **UNKNOWN** and keeps the current light command visible. Repeated inactive reports refresh the PIR timestamp without restarting the countdown.

`/run/smart-room/temperature.state` supplies the second column. Only `temperatured` reads the BME280. It publishes a snapshot on tmpfs with the temperature, sensor status, fan command and reason, error count, last error, sample time, interval and PID. The fan command describes the relay request. There is no fan speed feedback.

The UI checks process identity and flags samples older than three sampling intervals. The age calculation assumes continuous operation without suspend. The snapshot disappears on reboot and the daemon recreates it. A publication failure does not stop fan control.

## Project Structure

Each [application directory](src/README.md) contains its C source and a guide to its behavior and interfaces.

| Application | Responsibility | Source |
|---|---|---|
| [motiond](src/motiond/README.md) | Report PIR changes and synchronize the current sensor level | [motiond.c](src/motiond/motiond.c) |
| [lightingd](src/lightingd/README.md) | Control both PWM outputs and handle automatic and manual lighting | [lightingd.c](src/lightingd/lightingd.c) |
| [temperatured](src/temperatured/README.md) | Sample the BME280 and control the fan relay | [temperatured.c](src/temperatured/temperatured.c) |
| [smart-room-control](src/smart-room-control/README.md) | Send one command from the shell or Dialog and report the result | [smart-room-control.c](src/smart-room-control/smart-room-control.c) |

### Shared code and build files

- [common/](common/README.md) – Shared utilities.
- [hal/](hal/README.md) – Hardware abstraction layer.
- [include/](include/README.md) – Header files.
- [scripts/](scripts/README.md) – Interactive terminal controls.
- [config/](config/README.md) – Configuration files.
- [tests/](tests/README.md) – Test programs.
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

The patch installs the overlay source at the following path inside the course Buildroot tree.

`board/raspberrypi/overlays/smart-room-pwm-overlay.dts`

Boot configuration:

```ini
dtparam=i2c_arm=on
dtoverlay=smart-room-pwm
```

The [separate patch repository](https://github.com/LavyCo/smart-room-buildroot-patch) targets the original course archive `rpi-buildroot-2026.08.tar.gz`.

- The board's `config_5.txt` enables I2C and loads the overlay. Ensure `i2c-dev` is available at boot.
- The local `post-image.sh` uses the host `dtc -@` to compile the board copy of the DTS into `overlays/smart-room-pwm.dtbo` in the firmware directory before creating the boot partition.
- Verify that the resulting boot partition contains both the configuration and the compiled overlay.

### Smart Room Buildroot Package

Smart Room uses the Buildroot 2026.08 `generic-package` infrastructure.

The package cross-compiles three daemons and `smart-room-control`. It installs the menu, serial launcher, configuration and init scripts.

#### Why we chose BR2_EXTERNAL

We wanted the course Buildroot tree to remain an identifiable baseline. Keeping Smart Room in an external tree lets us register the package in menuconfig without editing Buildroot's built-in package list. When reviewing the patch, we can distinguish the application packaging from Raspberry Pi board changes.

- **Build integration.** `external.desc` names the tree, `Config.in` exposes the package and `external.mk` loads the package recipe. The recipe uses Buildroot's cross-compiler and dependency handling to build the application and install its binaries, configuration and startup scripts.
- **Boot behavior.** The external post-build script runs after the course board script. It adds the serial menu to BusyBox init while Monit supervises the daemons independently.
- **Board dependencies.** The Raspberry Pi 5 still needs the RP1 PWM overlay, firmware configuration and image-generation steps. Those changes must be accounted for when preparing the patch against the original course archive.

The patched recipe uses local sources. Keep `smart-room/` beside `rpi-buildroot-2026.08/`. The patch installs `buildroot-external/` inside the Buildroot directory.

#### Dependencies

- libgpiod
- c-periphery
- i2c-tools
- Monit, Dialog and ncurses for supervision and the terminal interface
- BusyBox init and `start-stop-daemon` on the tested image

#### Package configuration

Follow the [installation guide](https://github.com/LavyCo/smart-room-buildroot-patch) for input checksums and checkout instructions. With the archive freshly extracted, the application checked out alongside it and the patch repository in the same workspace, run:

```bash
cd rpi-buildroot-2026.08
git apply --check ../smart-room-buildroot-patch/smart-room.patch && git apply ../smart-room-buildroot-patch/smart-room.patch
make BR2_EXTERNAL="$PWD/buildroot-external" trn_raspberrypi5_defconfig
make BR2_EXTERNAL="$PWD/buildroot-external"
```

The resulting image is `output/images/sdcard.img`. Apply the patch only once per extraction.

#### Rebuild after local source changes

```bash
make smart-room-dirclean
make smart-room
make
```

The package clean step forces a fresh copy of the local sources. The final `make` refreshes `output/images/sdcard.img`.

#### Installed files

| File | Purpose |
|---|---|
| `/usr/bin/motiond` | PIR motion detection |
| `/usr/bin/lightingd` | Hardware PWM lighting control |
| `/usr/bin/temperatured` | Temperature and fan control |
| `/usr/bin/smart-room-control` | Local request and reply client |
| `/usr/bin/smart-room-ctl` | Interactive shell menu |
| `/usr/bin/smart-room-ui` | Serial launcher |
| `/usr/bin/dialog` | Terminal widgets |
| `/etc/smart_room.dialogrc` | Menu appearance |
| `/etc/init.d/S39console` | Reduce kernel console output at boot |
| `/etc/smart_room.conf` | System configuration |
| `/usr/bin/monit` | Supervisor installed by the Monit package |
| `/etc/monitrc` | Monitoring rules, mode 0600 |
| `/etc/init.d/S99monit` | Startup and shutdown script, mode 0755 |

The package recipe copies the local application sources. After changing revisions, rebuild the package and regenerate the image.

## Startup and recovery

BusyBox runs `rcS`, which invokes `S99monit start` before the login prompt. The script generates local credentials under `/run/smart-room/`, validates the configuration and starts Monit. The CLI communicates over `/run/smart-room-monit.sock` (0600). Keep the generated credentials private.

After `rcS`, the entry `ttyAMA0::wait:/usr/bin/smart-room-ui` runs the UI once. When it exits, init proceeds to the login consoles. Monit runs independently. No Screen session is required. On the tested Pi, `/var/log/messages` resolves to `/tmp/messages` on tmpfs. Copy logs before reboot. `S39console` reduces console output while kernel messages remain available through `dmesg`.

Monit checks each PID file every two seconds. On first boot, a missing process triggers its initial start. Look for the following running confirmation in syslog. PID checks establish process presence only. A stalled loop can still have a PID.

```sh
monit -c /etc/monitrc summary
monit -c /etc/monitrc status motiond
grep -E 'monit|motiond|lightingd|temperatured' /var/log/messages | tail -60
```

Three restarts within 30 cycles suspend monitoring for that service. The last instance may still be running. After correcting the fault, use `monit -c /etc/monitrc monitor motiond` for the motion service and recheck the summary. Save logs before reboot because this image stores them in RAM.

For planned maintenance, run `/etc/init.d/S99monit stop`. The script stops Monit first so it cannot relaunch the daemons during shutdown. It sends TERM to each daemon and waits for exit. Use `/etc/init.d/S99monit start` to restore supervision. The script also supports `restart` and `reload`. Reload validates and reloads the Monit rules. Restart the affected daemon to apply application settings.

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

### Standalone development only

Skip this section on a normally booted packaged image. For standalone tests, stop supervision first and use a shell in the deployment directory. Stop any existing instances before starting the daemons. Run standalone hardware tests only while the corresponding hardware is free. Ensure `/run/smart-room` exists with mode 0700 and is owned by the account running the daemons.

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

### Performance measurements

On 31 December 2026, we measured the following on the Raspberry Pi 5 running the clean Buildroot image.

| Requirement | Target | Observed result |
|---|---|---|
| NFR-01 · Lighting response | Motion to lighting command ≤ 100 ms | From PIR interrupt handler entry to the second PWM update, five trials averaged **126.8 µs** (0.1268 ms), with a range of 124–131 µs. |
| NFR-02 · Temperature sampling | Once per second | All 21 consecutive intervals between temperature state updates were **1,000 ms**. |
| NFR-03 · CPU usage | Average ≤ 5% of one core | The monitored processes averaged **0.367% of one core** over five minutes. |
| NFR-05 · Memory use | Combined RSS ≤ 20 MB | Peak combined resident memory across 31 samples was **7.926 MB** (7,740 KiB). |

**Lighting response.** Each trial began in AUTO with the lights off and the PIR inactive. Linux tracefs recorded `irq_handler_entry` for the PIR interrupt and successful `pwm_apply` events for both LED channels. The elapsed times to the second channel were 127, 131, 125, 127 and 124 µs. This measures the software path from interrupt handling through both PWM updates. Sensor detection time before the interrupt and the physical onset of light were outside the measurement.

**Temperature updates.** We compared successive `last_update_ms` values in `/run/smart-room/temperature.state`. These timestamps measure how often the controller published its state.

**CPU and memory.** During the five-minute run, motion triggered the lights and warming the sensor triggered the fan several times. We used CPU time counters from `/proc` and sampled combined `VmRSS` every 10 seconds, including the start and end. RSS rose from 7,696 to 7,740 KiB (+44 KiB) and remained at that level for the final two minutes. A longer test would be needed to rule out a slow memory leak.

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

### Monit and image validation · 25 December 2026

| Test environment | Observed result |
|---|---|
| Pi, temporary Monit configuration | Individual `SIGKILL` tests restarted each daemon. Lighting recovered during active motion with a brief interruption. The fan resumed under temporary test thresholds. |
| Pi, restart limit | Three restarts in nine cycles left `motiond` running but unmonitored. Manual monitoring resumed for the same PID. |
| VM, SD card | Read-back matched all 159,384,064 bytes of the new image. |
| Pi, packaged image | Monit started before login. All three processes ran from `/usr/bin` and reported OK. Two logged cycles showed 15 seconds to DIM and 5 more to OFF. |
| Pi, packaged stop | `S99monit stop` stopped the supervisor and all daemons. PID files, GPIO claims, exported PWM channels and the IPC address disappeared. |

### Clean build and Raspberry Pi 5 boot · 30 December 2026

The validation build used a fresh extraction of the course archive `rpi-buildroot-2026.08.tar.gz`, the 15-file Smart Room patch and an application-only export from commit `63f8c48`. The application directory `smart-room/` and the patched Buildroot directory were siblings. The external tree was inside the patched Buildroot directory.

The published [v1.0.0 patch](https://github.com/LavyCo/smart-room-buildroot-patch/blob/v1.0.0/smart-room.patch) matches the SHA-256 recorded for the validation patch (`875816d8ad6111858141dfd007118a4fd8a31bd1321e7f37308c8bffb19038eb`).

The build completed in 2 h 49 min. The flashed card matched all 159,384,064 bytes of the generated image. The Pi booted directly into the Dialog menu over UART without manual installation.

| Check | Observed result |
|---|---|
| Automatic lighting | Motion produced ON at 100%. Inactivity led to DIM at 20% and OFF at 0%. |
| Manual control | Both controllers showed MANUAL. Lighting held 70% with an inactive PIR and the fan command was ON at 22.78 °C. |
| Return to AUTO and Exit | After login, both snapshots showed AUTO and Monit reported all three services OK at nine minutes of uptime. |
| Temperature | The BME280 reported 22.46 °C, zero read errors and an OFF command due to low temperature. |
| Network at final check | Wi-Fi was disconnected and the IPv4 route table was empty. The console and local status checks worked. |

### v0.7.0 and v0.8.0 validation · 29 December 2026

| Environment | Observed result |
|---|---|
| Linux VM | 17 communication tests, 14 mock-server scenarios, 23 lighting tests and 6 fan tests passed. Simulated faults covered LED rollback and the fan override during sensor failure. |
| VM, separate processes | Motion left manual brightness at 70%. AUTO restored 100% with active PIR. Inactivity then switched the lights off. |
| Raspberry Pi 5, existing card | Dialog showed 70% brightness and a manual fan ON command at 19.82 °C. Returning both controllers to AUTO showed both OFF at 19.85 °C. The configuration matched its backup byte for byte. |
| Pi reboot, existing card | The serial menu opened at startup. After Exit and login, Monit reported all three processes OK. Both controllers reported AUTO. |
| Buildroot 2026.08 | Generated a 153 MiB SD image. Checked installed files and the single UI launch entry in the target tree. Verified backup checksums for the image, configuration and defconfig. |

The 29 December tests used the development card. The clean rebuild and boot results are recorded above.

### v0.6.0 validation · 28 December 2026

These earlier Pi tests used a temporary ARM64 Dialog bundle under `/tmp`. The v0.8.0 package installs the interface in the target filesystem.

| Controlled test | Observed result |
|---|---|
| Lighting cycle | 15 s after inactivity, the lights dimmed to 20% for 5 s before switching off. Motion during dimming restored full brightness. |
| Stop and start `motiond` | The PIR report was 23.1 s old while lighting data was 0.1 s old. The UI showed UNKNOWN until reports resumed. |
| Stop and start `lightingd` | The temperature column stayed live. PWM channels 2 and 3 and the IPC socket were released and reclaimed. Communication resumed in the next logged second. |
| Stop and start `temperatured` | The UI hid the old temperature. Motion still switched lighting from OFF to 100%. Fresh readings returned after startup. |

The operator used Monit for each stop and start. Only the selected daemon changed PID. These cases test isolation and resynchronization. Automatic restart after a crash is a separate test.

Host checks included ten lighting scenarios with real timerfd and simulated PWM and IPC, plus 26 status checks across two runs including missing PID files and recovery.

### v0.5.0 validation · 27 December 2026

| Check | Observed result |
|---|---|
| VM tests | 20 runtime status checks and 13 save integration scenarios passed. Service failure and rollback used simulated services. |
| Lighting on Pi | With 8 s inactivity and 3 s dimming, the log showed inactive at 02:18:33, DIM at 02:18:41 and OFF at 02:18:44. Dimming was visible at the configured 50%. |
| Fan hysteresis | At 27.92 °C the fan stayed off during warming and on during cooling with 30/25 °C thresholds. With 25.5/23.5 °C thresholds it switched on at 25.56 °C and off at 23.41 °C. |
| Sampling | 31 snapshots over 60 seconds produced 30 intervals of 2,000 ms with zero read errors in that run. |
| Service isolation | Each settings change restarted only its controller. Three requested lighting restarts completed within 13 seconds and monitoring remained active. Automatic crash limits require separate testing. |
| Cancel and restore | Cancelling preserved the file hash and PIDs. Restoring defaults reproduced all six numeric values. Whole-degree thresholds were saved as 30.0 and 25.0. |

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
| [v0.4.0](https://github.com/LavyCo/smart-room/tree/v0.4.0) | Monit supervision, restart limits, BusyBox startup and orderly shutdown |
| [v0.5.0](https://github.com/LavyCo/smart-room/tree/v0.5.0) | Dialog settings, selective Monit restarts and temperature snapshots |
| v0.6.0 | Combined lighting and temperature status, PIR freshness and service isolation |
| [v0.7.0](https://github.com/LavyCo/smart-room/tree/v0.7.0) | Manual and automatic controls, local control client and fan override |
| [v0.8.0](https://github.com/LavyCo/smart-room/tree/v0.8.0) | Packaged Dialog interface, automatic serial startup and console logging settings |
| [v1.0.0](https://github.com/LavyCo/smart-room/tree/v1.0.0) | Final project release with separate application and Buildroot repositories, clean Raspberry Pi 5 boot validation and offline operation |

## Planned work

- Repeat hardware recovery checks on the packaged image.

## Version Management

The project uses a single main branch, Git tags, and Semantic Versioning (MAJOR.MINOR.PATCH).

## Author

Lavy Cohen
