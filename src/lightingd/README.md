# lightingd

[Source](lightingd.c) · [Motion sender](../motiond/README.md) · [Control client](../smart-room-control/README.md) · [Project guide](../../README.md)

`lightingd` drives both LEDs at the same brightness through C-Periphery and hardware PWM channels 2 and 3 at 1 kHz. Monit supervises the daemon.

## Event handling

The `epoll` loop watches three inputs.

| Input | Responsibility |
|---|---|
| `@smart_room_motion` | Receive PIR events and record the latest report time |
| `timerfd` | End the inactivity or dimming period |
| `/run/smart-room/lighting.control` | Apply a brightness request or return to AUTO |

## Automatic lighting

The daemon starts in AUTO with the lights OFF. Motion sets both LEDs to ON (100%) and cancels any countdown. The first inactive report while ON starts the inactivity timer. Repeated inactive reports leave that timer running.

With the [repository settings](../../config/smart_room.conf), 15 seconds of inactivity lead to DIM at 20%. After another 5 seconds the LEDs turn OFF. Motion during either period immediately restores ON.

## Manual lighting

`smart-room-control lighting 70` cancels the countdown and sets both LEDs to 70%. The daemon still records PIR reports. **MANUAL** describes who controls the output, while **DIM** describes any brightness between 0% and 100%.

When switching back with `smart-room-control lighting auto`, only an active PIR report at most three seconds old turns the lights on. Otherwise they turn off. Requesting AUTO while already in AUTO preserves the current countdown.

## Status and failures

`/run/smart-room/lighting.state` records mode, light state, commanded brightness, PIR state, report and publication times, and PID. The daemon updates its commanded brightness only after both PWM writes succeed. If the second write fails, it attempts to restore the first channel to its previous level. A hardware error during a control request causes the daemon to exit for Monit recovery.
