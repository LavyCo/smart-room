
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <sys/epoll.h>

#include "gpio_hal.h"
#include "logger.h"
#include "ipc.h"

#define MAX_EVENTS 1
#define TIMEOUT_MS 1000

static volatile sig_atomic_t stop_requested = 0;

static void signal_handler(int signum)
{
    (void)signum;
    stop_requested = 1;
}

int main(void)
{
    GpioHandle pir = {0};
    struct epoll_event event = {0};
    struct epoll_event events[MAX_EVENTS];
    struct sigaction sa = {0};

    int epoll_fd = -1;
    int ipc_fd = -1;
    int gpio_fd;
    int ready;
    int motion_event;
    int result = EXIT_FAILURE;

    logger_init("motiond");
    ipc_fd = ipc_sender_init();

    if (ipc_fd < 0)
    {
        logger_error("IPC sender initialization failed");
        goto cleanup;
    }

    logger_info("IPC sender initialized");
    logger_info("motiond started");

    /* Configure termination signals */
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);

    if (sigaction(SIGINT, &sa, NULL) < 0 ||
        sigaction(SIGTERM, &sa, NULL) < 0)
    {
        logger_error("Signal configuration failed");
        goto cleanup;
    }

    /* Initialize PIR sensor */
    if (gpio_init_events(&pir, PIR_GPIO) != 0)
    {
        logger_error("PIR initialization failed");
        goto cleanup;
    }

    gpio_fd = gpio_get_event_fd(&pir);

    if (gpio_fd < 0)
    {
        logger_error("Failed to get GPIO event descriptor");
        goto cleanup;
    }

    /* Initialize epoll */
    epoll_fd = epoll_create1(EPOLL_CLOEXEC);

    if (epoll_fd < 0)
    {
        logger_error("epoll_create1 failed");
        goto cleanup;
    }

    event.events = EPOLLIN;
    event.data.fd = gpio_fd;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD,
                  gpio_fd, &event) < 0)
    {
        logger_error("epoll_ctl failed");
        goto cleanup;
    }

    logger_info("PIR monitoring started");

    /* Main event loop */
    while (!stop_requested)
    {
        ready = epoll_wait(epoll_fd, events,
                           MAX_EVENTS, TIMEOUT_MS);

        if (ready < 0)
        {
            if (errno == EINTR)
                continue;

            logger_error("epoll_wait failed");
            goto cleanup;
        }

        if (stop_requested)
            break;

        if (ready == 0)
            continue;

        if (!(events[0].events & EPOLLIN))
        {
            logger_error("Unexpected GPIO event");
            goto cleanup;
        }

        motion_event = gpio_read_event(&pir);

        if (motion_event == GPIO_EVENT_RISING)
        {
            logger_info("Motion detected");

            if (ipc_send_event(ipc_fd,
                            IPC_MOTION_DETECTED) != 0)
            {
                logger_warning("Failed to send motion event");
            }
        }
        else if (motion_event == GPIO_EVENT_FALLING)
        {
            logger_info("PIR signal inactive");

            if (ipc_send_event(ipc_fd,
                            IPC_MOTION_INACTIVE) != 0)
            {
                logger_warning("Failed to send inactive event");
            }
        }
        else
        {
            logger_error("GPIO event read failed");
            goto cleanup;
        }
    }

    result = EXIT_SUCCESS;

cleanup:
    ipc_sender_close(ipc_fd);
    if (epoll_fd >= 0)
        close(epoll_fd);

    gpio_close(&pir);

    logger_info("motiond stopped");
    logger_close();

    return result;
}
