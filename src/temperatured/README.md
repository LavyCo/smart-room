# temperatured

[Source](temperatured.c) · [Control client](../smart-room-control/README.md) · [Project guide](../../README.md)

`temperatured` samples the BME280 over I²C (`/dev/i2c-1`, address `0x76`) and commands the fan relay on GPIO24 (physical pin 18). The hardware layer uses libi2c and libgpiod. Monit supervises the daemon.

## Fan decisions

The `epoll` loop waits for a periodic `timerfd` or a request on `/run/smart-room/temperature.control`. A control request triggers a sensor update so the daemon can check the requested action immediately.

In AUTO, `fan_should_run()` uses two thresholds. The [repository settings](../../config/smart_room.conf) sample once per second.

| Temperature with default settings | Relay command |
|---|---|
| At or above 30 °C | ON |
| Above 25 °C and below 30 °C | Keep the previous command |
| At or below 25 °C | OFF |

This hysteresis avoids repeated switching near one threshold. In MANUAL, `smart-room-control fan on` or `smart-room-control fan off` selects the output while sampling continues. Run `smart-room-control fan auto` to resume threshold control.

## Sensor failure and recovery

If sensor initialization or reading fails, the daemon requests ON and retries initialization on a later update. A manual OFF request during the fault returns a safety override and preserves the prior selection. When readings recover, the active mode applies again.

Check `/run/smart-room/temperature.state` for the temperature, sensor status, error count, last error, mode, fan command and decision reason. During a sensor fault, look for `sensor_ok=0` and `fan_reason=fail_safe`. The fan command reports the relay request. The system has no fan speed feedback.
