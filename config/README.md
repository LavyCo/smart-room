# Configuration

| Repository file | Installed path | Purpose |
|---|---|---|
| [smart_room.conf](smart_room.conf) | `/etc/smart_room.conf` | Lighting delays, dim level, fan thresholds and sampling interval |
| [smart_room.dialogrc](smart_room.dialogrc) | `/etc/smart_room.dialogrc` | Dialog appearance |

With the supplied defaults, inactivity starts a 15-second delay. Both LEDs then dim to 20% for 5 seconds before turning off. The temperature controller samples once per second and uses 30 °C and 25 °C as the upper and lower thresholds.

Use **Lighting Settings** or **Temperature Settings** to save changes on the Pi. Saving a changed setting restarts the affected controller through Monit. **Manual Control** sends a runtime request and leaves the file unchanged.
