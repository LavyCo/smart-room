# Tests

## Linux host

From the repository root, build the native tests and run the socket checks in a temporary working directory.

```sh
(
    set -e
    make -B tests
    bin="$PWD/bin"
    work=$(mktemp -d)
    cd "$work"
    "$bin/test_timing"
    "$bin/test_ipc"
    timeout 10 "$bin/test_control"
)
```

[test_control.c](test_control.c) exercises request and reply handling, malformed messages and cleanup. [test_runtime_state.c](test_runtime_state.c) accepts a destination path and snapshot text. Use a temporary destination when testing publication.

## Raspberry Pi 5

The `hardware-tests` target builds the GPIO, PWM, PIR, BME280 and IPC receiver test programs. Use the Buildroot cross-toolchain described in the [project guide](../README.md). Before standalone tests, ensure the daemon owning the relevant hardware or socket has released it.

For a normal boot check, use System Status, test manual control, restore AUTO and exit the menu. Check that Monit still reports all three services OK.
