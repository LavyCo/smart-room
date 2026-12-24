
#ifndef IPC_H
#define IPC_H

#ifndef IPC_SOCKET_NAME
#define IPC_SOCKET_NAME "smart_room_motion"
#endif

typedef enum {
    IPC_MOTION_DETECTED = 1,
    IPC_MOTION_INACTIVE = 2
} IpcEvent;

int ipc_sender_init(void);

int ipc_receiver_init(void);

int ipc_send_event(int fd, IpcEvent event);

int ipc_receive_event(int fd, IpcEvent *event);

void ipc_sender_close(int fd);

void ipc_receiver_close(int fd);

#endif
