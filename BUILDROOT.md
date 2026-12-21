
# Buildroot Integration – Hardware PWM

## Environment

- Raspberry Pi 5
- Buildroot 2026.08
- ARM64 Toolchain
- C-Periphery 2.4.3

## 1. Kernel Configuration

Required kernel configuration:

```text
CONFIG_PWM=y
CONFIG_PWM_RP1=y
CONFIG_PINCTRL_RP1=y
```

## 2. Buildroot Package

Enable C-Periphery using:

```bash
make menuconfig
```

Required Buildroot configuration:

```text
BR2_PACKAGE_C_PERIPHERY=y
```

## 3. Device Tree Overlay

Copy the overlay source into the Buildroot board directory:

```bash
cd ~/rpi-buildroot-2026.08

mkdir -p board/raspberrypi5/overlays

cp ~/smart-room/overlays/smart-room-pwm-overlay.dts \
    board/raspberrypi5/overlays/
```

## 4. Boot Configuration

Edit:

`board/raspberrypi5/config_5.txt`

Add:

```ini
# Smart Room - Hardware PWM
dtoverlay=smart-room-pwm
```

## 5. Post-Image Script

Edit:

`board/raspberrypi5/post-image.sh`

Insert the following block after the GENIMAGE_TMP definition and before the genimage configuration generation:

```bash
# Smart Room - Hardware PWM Device Tree Overlay
mkdir -p "${BINARIES_DIR}/rpi-firmware/overlays"

"${HOST_DIR}/bin/dtc" -@ -I dts -O dtb \
    -o "${BINARIES_DIR}/rpi-firmware/overlays/smart-room-pwm.dtbo" \
    "${BOARD_DIR}/overlays/smart-room-pwm-overlay.dts"
```

## 6. Build Image

For an existing Buildroot build, refresh the firmware files and regenerate the image:

```bash
make rpi-firmware-reinstall
make
```

Generated image:

`output/images/sdcard.img`

## 7. Verify Boot Partition

```bash
output/host/bin/mtype -i output/images/boot.vfat ::config.txt

output/host/bin/mdir -i output/images/boot.vfat \
    ::overlays/smart-room-pwm.dtbo
```

## 8. Target Verification

On Raspberry Pi 5:

```bash
ls -l /sys/class/pwm/
cat /sys/class/pwm/pwmchip0/npwm
ls -l /usr/lib/libperiphery*
```

Expected configuration:

- PWM controller: pwmchip0
- Number of channels: 4
- LED1: GPIO18, Channel 2
- LED2: GPIO19, Channel 3
- C-Periphery library: libperiphery.so.2.4.3

## 9. Validation Status

- Device Tree Overlay compilation: PASS
- Buildroot image generation: PASS
- Boot partition content verification: PASS
- RP1 hardware PWM operation: PASS
- C-Periphery functional test: PASS
- Independent LED brightness control: PASS

Hardware testing was performed on the existing Raspberry Pi installation after manually deploying the overlay and library.

Booting from the newly generated SD card image has not yet been tested.
