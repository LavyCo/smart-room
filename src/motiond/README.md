# motiond

[Source](motiond.c) · [Lighting receiver](../lightingd/README.md) · [Project guide](../../README.md)

`motiond` reads the PIR sensor on GPIO17 (physical pin 11) and sends its state to `lightingd`. Monit starts and supervises the daemon.

## How reports reach the lights

1. At startup, `sync_pir_state()` reads the GPIO level through the libgpiod hardware abstraction layer. This supplies an initial report even if the signal is steady.
2. The main loop uses `epoll` to wait for a GPIO edge or a periodic `timerfd` expiration. Edges trigger immediate reports. Every second the timer triggers another read of the current level.
3. `send_pir_event()` sends one byte over the Linux abstract Unix datagram socket `@smart_room_motion`. The two events are `IPC_MOTION_DETECTED` and `IPC_MOTION_INACTIVE`.

## Why repeat a steady signal?

If the receiver restarts while the PIR stays active, there may be no new edge. The next periodic report lets the receiver recover. Repeated inactive reports refresh the timestamp without resetting the lighting countdown.

If delivery fails, the sender keeps reading the sensor and logs the failure and subsequent recovery. In **System Status**, check **PIR last report** to see when the lighting daemon last received a valid event. A fresh report confirms delivery. A stable input alone cannot establish whether the PIR is physically connected.
