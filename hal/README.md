# Hardware abstraction layer

The daemons call these modules to access Raspberry Pi 5 peripherals.

| Module | Interface | Used by |
|---|---|---|
| [gpio_hal.c](gpio_hal.c) | libgpiod for PIR edges on GPIO17 and relay output on GPIO24 | motiond, temperatured |
| [pwm_hal.c](pwm_hal.c) | C-Periphery for PWM channels 2 and 3 | lightingd |
| [i2c_hal.c](i2c_hal.c) | I²C bus transactions | BME280 driver |
| [bme280.c](bme280.c) | Sensor initialization and temperature readings | temperatured |

The [application code](../src/README.md) decides when to dim the lights or switch the fan. The HAL applies those decisions. The relay command alone cannot confirm fan rotation.
