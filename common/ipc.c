
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <stddef.h>

#include "ipc.h"


/* Build Linux abstract Unix socket address */
static socklen_t build_address(struct sockaddr_un *addr)
{
    static const char name[] = IPC_SOCKET_NAME;

    _Static_assert(sizeof(name) > 1,
                   "Empty IPC socket name");

    _Static_assert(sizeof(name) <= sizeof(addr->sun_path),
                   "IPC name too long");

    addr->sun_family = AF_UNIX;

    addr->sun_path[0] = '\0';

    memcpy(addr->sun_path + 1,
           name,
           sizeof(name) - 1);

    return offsetof(struct sockaddr_un, sun_path)
           + sizeof(name);
}

int ipc_sender_init(void)
{
    return socket(AF_UNIX,
                  SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC,
                  0);
}

int ipc_receiver_init(void)
{
    struct sockaddr_un addr = {0};
    socklen_t addr_len;
    int fd;
    int saved_errno;

    fd = socket(AF_UNIX,
                SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC,
                0);

    if (fd < 0)
        return -1;

    addr_len = build_address(&addr);

    if (bind(fd, (struct sockaddr *)&addr,
             addr_len) < 0)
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
    socklen_t addr_len;
    uint8_t message;
    ssize_t sent;

    if (event != IPC_MOTION_DETECTED &&
        event != IPC_MOTION_INACTIVE)
    {
        errno = EINVAL;
        return -1;
    }

    message = (uint8_t)event;

    addr_len = build_address(&addr);

    sent = sendto(fd, &message, sizeof(message), 0,
                  (struct sockaddr *)&addr,
                  addr_len);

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
        close(fd);
}
