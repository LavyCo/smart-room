# C headers

The [Makefile](../Makefile) adds this directory to the compiler search path with `-Iinclude`.

- [ipc.h](ipc.h) defines PIR events and the motion socket interface.
- [control.h](control.h) defines control endpoints, request and reply layouts, modes, results and the timeout. Check both the client and daemons when changing the protocol.
- [config.h](config.h), [runtime_state.h](runtime_state.h), [timing.h](timing.h), [signals.h](signals.h) and [logger.h](logger.h) expose the shared runtime interfaces.
- [gpio_hal.h](gpio_hal.h), [pwm_hal.h](pwm_hal.h), [i2c_hal.h](i2c_hal.h) and [bme280.h](bme280.h) expose the hardware interfaces.

See the [shared modules](../common/README.md) and [hardware layer](../hal/README.md) for implementations.
