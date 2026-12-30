# Terminal interface

[smart-room-ctl](smart-room-ctl) is the shell menu used on the serial console. The packaged system opens it at boot. To reopen it after logging in on the Pi, run `/usr/bin/smart-room-ui`.

| Menu | Action |
|---|---|
| System Status | Read Monit status and both snapshots in `/run/smart-room/`. Select Refresh to update the display. |
| Lighting Settings / Temperature Settings | Validate and save [configuration](../config/README.md) changes. |
| Manual Control / Automatic Mode | Invoke [smart-room-control](../src/smart-room-control/README.md) for the selected device. |
| Exit | Close the menu. The controllers continue under Monit. |

After exiting, run `monit -B -c /etc/monitrc summary` on the Pi to check supervision. The serial interface works without Wi-Fi.
