# Applications

Monit supervises three long-running daemons. The command-line client runs once per request.

| Program | Role |
|---|---|
| [motiond](motiond/README.md) | Report PIR edges and repeat the current level every second. |
| [lightingd](lightingd/README.md) | Combine motion, timers and manual requests to drive both PWM outputs. |
| [temperatured](temperatured/README.md) | Read the BME280 and control the fan relay, including sensor fault handling. |
| [smart-room-control](smart-room-control/README.md) | Send a command to one controller and report the reply. |

The [terminal menu](../scripts/README.md) can exit while all three daemons keep running. The [top-level Makefile](../Makefile) builds all four programs with the `all` target.
