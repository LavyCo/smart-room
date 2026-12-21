#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include "ipc.h"

static volatile sig_atomic_t stop_requested = 0;

static void signal_handler(int signum)
{
    (void)signum;
    stop_requested = 1;
}

int main(void)
{
    int fd;
    int result = EXIT_SUCCESS;
    IpcEvent event;

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    fd = ipc_receiver_init();

    if (fd < 0)
    {
        perror("IPC receiver initialization failed");
        return EXIT_FAILURE;
    }

    printf("IPC receiver started\n");

    while (!stop_requested)
    {
        if (ipc_receive_event(fd, &event) == 0)
        {
            if (event == IPC_MOTION_DETECTED)
                printf("Received: MOTION_DETECTED\n");

            else if (event == IPC_MOTION_INACTIVE)
                printf("Received: MOTION_INACTIVE\n");
        }
        else
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
            {
                usleep(100000);
                continue;
            }

            if (errno == EINTR)
                continue;

            perror("IPC receive failed");
            result = EXIT_FAILURE;
            break;
        }
    }

    ipc_receiver_close(fd);

    printf("IPC receiver stopped\n");

    return result;
}