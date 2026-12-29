#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <stddef.h>

#include "control.h"

/* Initialize a filesystem Unix domain control socket */
int control_server_init(ControlServer *server,
                        const char *path)
{
    struct sockaddr_un addr = {0};
    struct stat st;

    char lock_path[sizeof(addr.sun_path) + 6];

    int saved_errno;
    int bound = 0;

    /* Validate arguments */
    if (server == NULL || path == NULL ||
        path[0] == '\0')
    {
        errno = EINVAL;
        return -1;
    }

    server->socket_fd = -1;
    server->lock_fd = -1;
    server->path[0] = '\0';

    /* Validate socket path length */
    if (strlen(path) >= sizeof(addr.sun_path))
    {
        errno = ENAMETOOLONG;
        return -1;
    }

    /* Build the lock file path */
    int n = snprintf(lock_path,
                     sizeof(lock_path),
                     "%s.lock",
                     path);

    if (n < 0 || (size_t)n >= sizeof(lock_path))
    {
        errno = ENAMETOOLONG;
        return -1;
    }

    /* Open a private lock file */
    server->lock_fd = open(lock_path,
                           O_CREAT | O_RDWR |
                           O_CLOEXEC | O_NOFOLLOW,
                           0600);

    if (server->lock_fd < 0)
        return -1;

    /* Prevent multiple server instances */
    if (flock(server->lock_fd,
              LOCK_EX | LOCK_NB) != 0)
    {
        goto fail;
    }

    /* Remove a stale socket from a previous instance */
    if (lstat(path, &st) == 0)
    {
        if (!S_ISSOCK(st.st_mode))
        {
            errno = EEXIST;
            goto fail;
        }

        if (unlink(path) != 0)
            goto fail;
    }
    else if (errno != ENOENT)
    {
        goto fail;
    }

    /* Create a non-blocking datagram socket */
    server->socket_fd = socket(AF_UNIX,
                               SOCK_DGRAM |
                               SOCK_NONBLOCK |
                               SOCK_CLOEXEC,
                               0);

    if (server->socket_fd < 0)
        goto fail;

    addr.sun_family = AF_UNIX;

    memcpy(addr.sun_path,
           path,
           strlen(path) + 1);

    /* Bind the socket to its filesystem path */
    if (bind(server->socket_fd,
             (struct sockaddr *)&addr,
             sizeof(addr)) != 0)
    {
        goto fail;
    }

    bound = 1;

    /* Restrict access to the socket owner */
    if (chmod(path, 0600) != 0)
        goto fail;

    memcpy(server->path,
           path,
           strlen(path) + 1);

    return 0;

fail:
    saved_errno = errno;

    if (bound)
        unlink(path);

    if (server->socket_fd >= 0)
    {
        close(server->socket_fd);
        server->socket_fd = -1;
    }

    if (server->lock_fd >= 0)
    {
        close(server->lock_fd);
        server->lock_fd = -1;
    }

    errno = saved_errno;

    return -1;
}

/* Release control socket resources */
void control_server_close(ControlServer *server)
{
    if (server == NULL)
        return;

    if (server->socket_fd >= 0)
    {
        close(server->socket_fd);
        server->socket_fd = -1;
    }

    if (server->path[0] != '\0')
    {
        unlink(server->path);
        server->path[0] = '\0';
    }

    if (server->lock_fd >= 0)
    {
        close(server->lock_fd);
        server->lock_fd = -1;
    }
}
/* Receive a control request from a local client */
int control_server_receive(ControlServer *server,
                           ControlRequest *request,
                           ControlPeer *peer)
{
    ssize_t received;

    /* Validate arguments */
    if (server == NULL ||
        request == NULL ||
        peer == NULL ||
        server->socket_fd < 0)
    {
        errno = EINVAL;
        return -1;
    }

    memset(request, 0, sizeof(*request));
    memset(peer, 0, sizeof(*peer));

    peer->address_length = sizeof(peer->address);

    /* Receive the request and sender address */
    received = recvfrom(server->socket_fd,
                        request,
                        sizeof(*request),
                        MSG_TRUNC,
                        (struct sockaddr *)&peer->address,
                        &peer->address_length);

    /* Handle non-blocking socket conditions */
    if (received < 0)
    {
        if (errno == EAGAIN ||
            errno == EWOULDBLOCK ||
            errno == EINTR)
        {
            return 0;
        }

        return -1;
    }

    /* Reject incomplete or oversized messages */
    if (received != (ssize_t)sizeof(*request))
    {
        errno = EBADMSG;
        return -1;
    }

    /* Verify that the client has a return address */
    if (peer->address_length <=
            offsetof(struct sockaddr_un, sun_path) ||
        peer->address_length > sizeof(peer->address) ||
        peer->address.sun_family != AF_UNIX)
    {
        errno = EBADMSG;
        return -1;
    }

    return 1;
}
/* Validate protocol version, command and value */
ControlResult control_validate_request(
    const ControlRequest *request)
{
    if (request == NULL)
        return CONTROL_INVALID_COMMAND;

    /* Check protocol compatibility */
    if (request->version != CONTROL_VERSION)
        return CONTROL_INVALID_VERSION;

    /* Reserved field must remain zero */
    if (request->reserved != 0)
        return CONTROL_INVALID_VALUE;

    switch (request->command)
    {
        case CONTROL_SET_AUTO:

            if (request->value != 0)
                return CONTROL_INVALID_VALUE;

            break;

        case CONTROL_SET_BRIGHTNESS:

            if (request->value > 100 ||
                request->value % 10 != 0)
            {
                return CONTROL_INVALID_VALUE;
            }

            break;

        case CONTROL_SET_FAN:

            if (request->value > 1)
                return CONTROL_INVALID_VALUE;

            break;

        default:

            return CONTROL_INVALID_COMMAND;
    }

    return CONTROL_OK;
}

/* Reply to the client that sent the request */
int control_server_reply(ControlServer *server,
                         const ControlPeer *peer,
                         const ControlResponse *response)
{
    ssize_t sent;

    /* Validate arguments */
    if (server == NULL ||
        peer == NULL ||
        response == NULL ||
        server->socket_fd < 0 ||
        peer->address_length <=
            offsetof(struct sockaddr_un, sun_path) ||
        peer->address_length > sizeof(peer->address) ||
        peer->address.sun_family != AF_UNIX)
    {
        errno = EINVAL;
        return -1;
    }

    /* Send the response to the original sender */
    sent = sendto(server->socket_fd,
                  response,
                  sizeof(*response),
                  0,
                  (const struct sockaddr *)&peer->address,
                  peer->address_length);

    if (sent < 0)
        return -1;

    if (sent != (ssize_t)sizeof(*response))
    {
        errno = EIO;
        return -1;
    }

    return 0;
}
