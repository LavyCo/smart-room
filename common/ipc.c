
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>
#include <sys/socket.h>
#include <sys/un.h>

#include "ipc.h"

int ipc_sender_init(void)
{
    return socket(AF_UNIX,
                  SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC,
                  0);
}

int ipc_receiver_init(void)
{
    struct sockaddr_un addr = {0};
    int fd;
    int saved_errno;

    fd = socket(AF_UNIX,
                SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC,
                0);

    if (fd < 0)
        return -1;

    addr.sun_family = AF_UNIX;

    strcpy(addr.sun_path, IPC_SOCKET_PATH);

    if (bind(fd, (struct sockaddr *)&addr,
             sizeof(addr)) < 0)
    {
        saved_errno = errno;
        close(fd);
        errno = saved_errno;
        return -1;
    }

    return fd;
}

int ipc_send_event(int fd, IpcEvent event)
{
    struct sockaddr_un addr = {0};
    uint8_t message;
    ssize_t sent;

    if (event != IPC_MOTION_DETECTED &&
        event != IPC_MOTION_INACTIVE)
    {
        errno = EINVAL;
        return -1;
    }

    message = (uint8_t)event;

    addr.sun_family = AF_UNIX;

    strcpy(addr.sun_path, IPC_SOCKET_PATH);

    sent = sendto(fd, &message, sizeof(message), 0,
                  (struct sockaddr *)&addr,
                  sizeof(addr));

    if (sent < 0)
        return -1;

    if (sent != sizeof(message))
    {
        errno = EIO;
        return -1;
    }

    return 0;
}

int ipc_receive_event(int fd, IpcEvent *event)
{
    uint8_t message;
    ssize_t received;

    if (event == NULL)
    {
        errno = EINVAL;
        return -1;
    }

    received = recv(fd, &message,
                    sizeof(message), MSG_TRUNC);

    if (received < 0)
        return -1;

    if (received != sizeof(message))
    {
        errno = EBADMSG;
        return -1;
    }

    if (message != IPC_MOTION_DETECTED &&
        message != IPC_MOTION_INACTIVE)
    {
        errno = EBADMSG;
        return -1;
    }

    *event = (IpcEvent)message;

    return 0;
}

void ipc_sender_close(int fd)
{
    if (fd >= 0)
        close(fd);
}

void ipc_receiver_close(int fd)
{
    if (fd >= 0)
    {
        close(fd);
        unlink(IPC_SOCKET_PATH);
    }
}
