
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <stdint.h>

#include "signals.h"
#include "gpio_hal.h"
#include "logger.h"
#include "ipc.h"

#define MAX_EVENTS 2
#define TIMEOUT_MS 1000
#define SYNC_INTERVAL_SEC 1

/* Send PIR event and track IPC communication errors */
static void send_pir_event(int ipc_fd, IpcEvent event)
{
    static int last_error = 0;

    if (ipc_send_event(ipc_fd, event) != 0)
    {
        int saved_errno = errno;

        if (saved_errno != last_error)
        {
            logger_warning_errno("Failed to send PIR event",
                                 saved_errno);

            last_error = saved_errno;
        }

        return;
    }

    if (last_error != 0)
    {
        logger_info("IPC communication restored");
        last_error = 0;
    }
}

/* Synchronize the current PIR state with lightingd */
static int sync_pir_state(GpioHandle *pir, int ipc_fd)
{
    int value;
    IpcEvent event;

    value = gpio_read(pir);

    if (value < 0)
    {
        int saved_errno = errno;

        logger_error_errno("Failed to read PIR state",
                           saved_errno);
        return -1;
    }

    event = (value == 1)
            ? IPC_MOTION_DETECTED
            : IPC_MOTION_INACTIVE;

    send_pir_event(ipc_fd, event);

    return 0;
}
/* Create and start periodic PIR synchronization timer */
static int init_sync_timer(void)
{
    struct itimerspec timer = {0};
    int fd;

    fd = timerfd_create(CLOCK_MONOTONIC,
                        TFD_NONBLOCK | TFD_CLOEXEC);

    if (fd < 0)
    {
        logger_error_errno("Failed to create sync timer",
                           errno);
        return -1;
    }

    timer.it_value.tv_sec = SYNC_INTERVAL_SEC;
    timer.it_interval.tv_sec = SYNC_INTERVAL_SEC;

    if (timerfd_settime(fd, 0, &timer, NULL) < 0)
    {
        int saved_errno = errno;

        close(fd);

        logger_error_errno("Failed to start sync timer",
                           saved_errno);
        return -1;
    }

    logger_info("PIR synchronization timer initialized");

    return fd;
}

/* Handle periodic PIR synchronization */
static int handle_sync_timer(int timer_fd,
                             GpioHandle *pir,
                             int ipc_fd)
{
    uint64_t expirations;
    ssize_t bytes_read;

    bytes_read = read(timer_fd,
                      &expirations,
                      sizeof(expirations));

    if (bytes_read < 0)
    {
        if (errno == EAGAIN || errno == EWOULDBLOCK ||
            errno == EINTR)
        {
            return 0;
        }

        logger_error_errno("Failed to read sync timer",
                           errno);
        return -1;
    }

    if (bytes_read != sizeof(expirations))
    {
        logger_error("Invalid sync timer read");
        return -1;
    }

    return sync_pir_state(pir, ipc_fd);
}

int main(void)
{
    GpioHandle pir = {0};
    struct epoll_event event = {0};
    struct epoll_event events[MAX_EVENTS];
   
    

    int epoll_fd = -1;
    int ipc_fd = -1;
    int sync_timer_fd = -1;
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
    if (signals_init() != 0)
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

    /* Initialize periodic synchronization timer */
    sync_timer_fd = init_sync_timer();

    if (sync_timer_fd < 0)
        goto cleanup;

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
    /* Register synchronization timer */
    event.events = EPOLLIN;
    event.data.fd = sync_timer_fd;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD,
                sync_timer_fd, &event) < 0)
    {
        logger_error_errno("Failed to register sync timer",
                        errno);
        goto cleanup;
    }

    /* Synchronize PIR state at startup */
    if (sync_pir_state(&pir, ipc_fd) != 0)
        goto cleanup;

    logger_info("PIR monitoring started");

    /* Main event loop */
    while (!signals_stop_requested())
    {
        ready = epoll_wait(epoll_fd, events,
                        MAX_EVENTS, TIMEOUT_MS);

        if (ready < 0)
        {
            if (errno == EINTR)
                continue;

            logger_error_errno("epoll_wait failed", errno);
            goto cleanup;
        }

        if (signals_stop_requested())
            break;

        /* Handle GPIO events first */
        for (int i = 0; i < ready; i++)
        {
            if (events[i].events & (EPOLLERR | EPOLLHUP))
            {
                logger_error("epoll descriptor error");
                goto cleanup;
            }

            if (events[i].data.fd != gpio_fd)
                continue;

            motion_event = gpio_read_event(&pir);

            if (motion_event == GPIO_EVENT_RISING)
            {
                logger_info("Motion detected");

                send_pir_event(ipc_fd, IPC_MOTION_DETECTED);
            }
            else if (motion_event == GPIO_EVENT_FALLING)
            {
                logger_info("PIR signal inactive");

                send_pir_event(ipc_fd, IPC_MOTION_INACTIVE);
            }
            else
            {
                logger_error("GPIO event read failed");
                goto cleanup;
            }
        }

        /* Handle periodic synchronization */
        for (int i = 0; i < ready; i++)
        {
            if (events[i].data.fd == sync_timer_fd)
            {
                if (handle_sync_timer(sync_timer_fd,
                                    &pir,
                                    ipc_fd) != 0)
                {
                    goto cleanup;
                }
            }
        }
    }

    result = EXIT_SUCCESS;

cleanup:
    if (epoll_fd >= 0)
        close(epoll_fd);

    if (sync_timer_fd >= 0)
        close(sync_timer_fd);

    gpio_close(&pir);

    ipc_sender_close(ipc_fd);

    logger_info("motiond stopped");
    logger_close();

    return result;
}