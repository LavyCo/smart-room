#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <sys/epoll.h>
#include "gpio_hal.h"

#define MAX_EVENTS 1
#define TIMEOUT_MS 60000

int main(void)
{
    GpioHandle pir = {0};
    struct epoll_event event = {0};
    struct epoll_event events[MAX_EVENTS];

    int epoll_fd = -1;
    int gpio_fd;
    int ready;
    int motion_event;
    int result = EXIT_FAILURE;

    if (gpio_init_events(&pir, PIR_GPIO) != 0)
    {
        perror("PIR initialization failed");
        goto cleanup;
    }

    gpio_fd = gpio_get_event_fd(&pir);

    if (gpio_fd < 0)
        goto cleanup;

    epoll_fd = epoll_create1(EPOLL_CLOEXEC);

    if (epoll_fd < 0)
    {
        perror("epoll_create1 failed");
        goto cleanup;
    }

    event.events = EPOLLIN;
    event.data.fd = gpio_fd;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD,
                  gpio_fd, &event) < 0)
    {
        perror("epoll_ctl failed");
        goto cleanup;
    }

    printf("PIR event monitoring started\n");

    while (1)
    {
        ready = epoll_wait(epoll_fd, events,
                           MAX_EVENTS, TIMEOUT_MS);

        if (ready < 0)
        {
            if (errno == EINTR)
                continue;

            perror("epoll_wait failed");
            goto cleanup;
        }

        if (ready == 0)
        {
            printf("No GPIO events for 60 seconds\n");
            break;
        }

        if (!(events[0].events & EPOLLIN))
        {
            fprintf(stderr, "Unexpected GPIO event\n");
            goto cleanup;
        }

        motion_event = gpio_read_event(&pir);

        if (motion_event == GPIO_EVENT_RISING)
            printf("RISING EDGE: Motion detected\n");
        else if (motion_event == GPIO_EVENT_FALLING)
            printf("FALLING EDGE: No motion\n");
        else
        {
            fprintf(stderr, "GPIO event read failed\n");
            goto cleanup;
        }
    }

    result = EXIT_SUCCESS;

cleanup:
    if (epoll_fd >= 0)
        close(epoll_fd);

    gpio_close(&pir);

    if (result == EXIT_SUCCESS)
        printf("PIR event test completed successfully\n");

    return result;
}