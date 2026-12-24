
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ipc.h"
/* Verify receiver recovery after an unexpected crash */
static int test_crash_recovery(int sender_fd)
{
    int status;
    pid_t child = fork();

    if (child < 0)
        return -1;

    if (child == 0)
    {
        if (ipc_receiver_init() < 0)
            _exit(EXIT_FAILURE);

        raise(SIGKILL);

        _exit(EXIT_FAILURE);
    }

    while (waitpid(child, &status, 0) < 0)
    {
        if (errno != EINTR)
            return -1;
    }

    if (!WIFSIGNALED(status) ||
        WTERMSIG(status) != SIGKILL)
    {
        return -1;
    }

    int fd = ipc_receiver_init();

    if (fd < 0)
        return -1;

    IpcEvent event;

    int ok = ipc_send_event(sender_fd,
                            IPC_MOTION_DETECTED) == 0 &&
             ipc_receive_event(fd, &event) == 0 &&
             event == IPC_MOTION_DETECTED;

    ipc_receiver_close(fd);

    return ok ? 0 : -1;
}
int main(void)
{
    int sender_fd = -1;
    int receiver_fd = -1;
    int result = EXIT_FAILURE;
    IpcEvent event;

    /* Test 1: Initialize sockets */
    receiver_fd = ipc_receiver_init();

    if (receiver_fd < 0)
    {
        perror("Receiver initialization failed");
        goto cleanup;
    }

    sender_fd = ipc_sender_init();

    if (sender_fd < 0)
    {
        perror("Sender initialization failed");
        goto cleanup;
    }

    printf("Test 1: Socket initialization - PASS\n");
    /* Verify exclusive receiver ownership */
    int duplicate = ipc_receiver_init();

    if (duplicate >= 0 || errno != EADDRINUSE)
    {
        ipc_receiver_close(duplicate);

        fprintf(stderr, "Duplicate receiver check failed\n");
        goto cleanup;
    }

    printf("Duplicate receiver rejected - PASS\n");

    /* Test 2: Motion detected */
    if (ipc_send_event(sender_fd,
                       IPC_MOTION_DETECTED) != 0)
        goto cleanup;

    if (ipc_receive_event(receiver_fd, &event) != 0 ||
        event != IPC_MOTION_DETECTED)
        goto cleanup;

    printf("Test 2: Motion detected - PASS\n");

    /* Test 3: Motion inactive */
    if (ipc_send_event(sender_fd,
                       IPC_MOTION_INACTIVE) != 0)
        goto cleanup;

    if (ipc_receive_event(receiver_fd, &event) != 0 ||
        event != IPC_MOTION_INACTIVE)
        goto cleanup;

    printf("Test 3: Motion inactive - PASS\n");

    /* Test 4: Empty receive queue */
    if (ipc_receive_event(receiver_fd, &event) != -1 ||
        (errno != EAGAIN && errno != EWOULDBLOCK))
        goto cleanup;

    printf("Test 4: Non-blocking receive - PASS\n");


    /* Test 5: Receiver unavailable */
    ipc_receiver_close(receiver_fd);
    receiver_fd = -1;

    if (ipc_send_event(sender_fd,
                    IPC_MOTION_DETECTED) != -1 ||
        errno != ECONNREFUSED)
        goto cleanup;

    printf("Test 5: Receiver unavailable - PASS\n");

    /* Test 6: Receiver crash recovery */
    if (test_crash_recovery(sender_fd) != 0)
    {
        fprintf(stderr, "Receiver restart after SIGKILL failed\n");
        goto cleanup;
    }

    printf("Test 6: Restart after SIGKILL with original sender - PASS\n");

    result = EXIT_SUCCESS;

cleanup:
    ipc_sender_close(sender_fd);
    ipc_receiver_close(receiver_fd);

    if (result == EXIT_SUCCESS)
        printf("IPC test completed successfully\n");
    else
        fprintf(stderr, "IPC test failed\n");

    return result;
}
