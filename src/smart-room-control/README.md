# smart-room-control

[Source](smart-room-control.c) · [Protocol](../../include/control.h) · [Dialog menu](../../scripts/smart-room-ctl) · [Project guide](../../README.md)

This command-line client sends one request to a running controller, reports the result and exits. The Dialog menu uses the same client. Each daemon retains control of its hardware, and these commands leave `/etc/smart_room.conf` unchanged.

## Usage on the Pi

Run as root. Each example changes the selected controller immediately. The final command in each group restores automatic operation.

```sh
smart-room-control lighting 70
smart-room-control lighting 0
smart-room-control lighting auto

smart-room-control fan on
smart-room-control fan off
smart-room-control fan auto
```

Lighting accepts 0 through 100 in steps of 10. A successful request prints two lines, for example:

```text
mode=MANUAL
value=70
```

The returned value is brightness in percent for lighting or the relay command (0 or 1) for the fan.

## Request and reply

| Target | Unix datagram socket |
|---|---|
| [lightingd](../lightingd/README.md) | `/run/smart-room/lighting.control` |
| [temperatured](../temperatured/README.md) | `/run/smart-room/temperature.control` |

Protocol version 1 uses four bytes in each direction. A request carries version, command, value and a reserved zero byte. A reply carries version, result, mode and value. The client uses `poll()` with a two-second response timeout.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | Request succeeded |
| 1 | Invalid arguments |
| 2 | Communication error or invalid reply |
| 3 | Controller rejected the request or reported a hardware error |
| 4 | Safety override blocked the request |
| 5 | Timed out waiting for a reply |

After a timeout, refresh **System Status** before retrying. The controller may have applied the command even if the reply did not arrive.
