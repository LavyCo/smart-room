# Shared C modules

The [Makefile](../Makefile) links the required modules directly into each program.

| Module | Responsibility |
|---|---|
| [ipc.c](ipc.c) | Send and receive PIR reports on the abstract Unix datagram socket. |
| [control.c](control.c) | Manage controller sockets, validate requests and send replies. |
| [runtime_state.c](runtime_state.c) | Publish a snapshot through an atomic file replacement. |
| [timing.c](timing.c) | Supply monotonic timestamps in milliseconds. |
| [config.c](config.c) | Read application settings. |
| [signals.c](signals.c) | Let the event loops detect a shutdown request. |
| [logger.c](logger.c) | Send application messages to syslog. |

Motion reports travel one way. Control commands require a reply. The menu reads the published snapshots separately, so refreshing the display does not issue hardware commands.
