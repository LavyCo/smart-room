#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <stdint.h>
#include <stdio.h>

#include "signals.h"
#include "logger.h"
#include "config.h"
#include "pwm_hal.h"
#include "ipc.h"
#include "runtime_state.h"
#include "timing.h"


#define MAX_EVENTS 2
#define TIMEOUT_MS 1000

#define BRIGHTNESS_OFF 0
#define BRIGHTNESS_FULL 100

typedef enum
{
    LIGHT_OFF = 0,
    LIGHT_ON,
    LIGHT_DIM
} LightState;

typedef enum
{
    PIR_UNKNOWN = 0,
    PIR_ACTIVE,
    PIR_INACTIVE
} PirState;

typedef struct
{
    SmartRoomConfig config;

    PwmHandle led1;
    PwmHandle led2;

    LightState current_state;
    PirState last_pir_state;

    int64_t pir_rx_ms;
    int publish_failed;

    int ipc_fd;
    int timer_fd;
    int epoll_fd;

} LightingContext;


static int set_light_state(PwmHandle *led1,
                           PwmHandle *led2,
                           LightState state,
                           const SmartRoomConfig *config)
{
    unsigned int brightness;

    switch (state)
    {
        case LIGHT_OFF:
            brightness = BRIGHTNESS_OFF;
            break;

        case LIGHT_ON:
            brightness = BRIGHTNESS_FULL;
            break;

        case LIGHT_DIM:
            brightness = config->dim_brightness_percent;
            break;

        default:
            logger_error("Invalid lighting state");
            return -1;
    }

    if (pwm_hal_set_brightness(led1, brightness) != 0)
    {
        logger_error("Failed to set LED1 brightness");
        return -1;
    }

    if (pwm_hal_set_brightness(led2, brightness) != 0)
    {
        logger_error("Failed to set LED2 brightness");
        return -1;
    }

    switch (state)
    {
        case LIGHT_OFF:
            logger_info("Lighting state: OFF");
            break;

        case LIGHT_ON:
            logger_info("Lighting state: ON");
            break;

        case LIGHT_DIM:
            logger_info("Lighting state: DIM");
            break;
    }

    return 0;
}
static int start_timer(int timer_fd, int seconds)
{
    struct itimerspec timer = {0};

    if (seconds <= 0)
    {
        logger_error("Invalid timer duration");
        return -1;
    }

    timer.it_value.tv_sec = seconds;

    if (timerfd_settime(timer_fd, 0, &timer, NULL) < 0)
    {
        logger_error("Failed to start timer");
        return -1;
    }

    return 0;
}
static int stop_timer(int timer_fd)
{
    struct itimerspec timer = {0};

    if (timerfd_settime(timer_fd, 0, &timer, NULL) < 0)
    {
        logger_error("Failed to stop timer");
        return -1;
    }

    return 0;
}
static int init_config(LightingContext *ctx)
{
    /* Load configuration */
    if (config_load(CONFIG_PATH, &ctx->config) != 0)
    {
        logger_error("Failed to load configuration");
        return -1;
    }

    /* Validate lighting configuration */
    if (ctx->config.inactivity_timeout_sec <= 0 ||
        ctx->config.dim_duration_sec <= 0 ||
        ctx->config.dim_brightness_percent <= 0 ||
        ctx->config.dim_brightness_percent >= 100)
    {
        logger_error("Invalid lighting configuration");
        return -1;
    }

    logger_info("Configuration loaded successfully");

    return 0;
}

static int init_pwm(LightingContext *ctx)
{
    if (pwm_hal_init(&ctx->led1, LED1_PWM_CHANNEL) != 0)
    {
        logger_error("LED1 initialization failed");
        return -1;
    }

    if (pwm_hal_init(&ctx->led2, LED2_PWM_CHANNEL) != 0)
    {
        logger_error("LED2 initialization failed");
        return -1;
    }

    if (set_light_state(&ctx->led1,
                        &ctx->led2,
                        ctx->current_state,
                        &ctx->config) != 0)
    {
        return -1;
    }

    logger_info("Hardware PWM initialized");

    return 0;
}
static int init_ipc(LightingContext *ctx)
{
    ctx->ipc_fd = ipc_receiver_init();

    if (ctx->ipc_fd < 0)
    {
        if (errno == EADDRINUSE)
        {
            logger_error("IPC receiver name already in use");
        }
        else
        {
            logger_error("IPC receiver initialization failed");
        }

        return -1;
    }

    logger_info("IPC receiver initialized");

    return 0;
}
static int init_timer(LightingContext *ctx)
{
    ctx->timer_fd = timerfd_create(CLOCK_MONOTONIC,
                                  TFD_NONBLOCK | TFD_CLOEXEC);

    if (ctx->timer_fd < 0)
    {
        logger_error("Timer initialization failed");
        return -1;
    }

    logger_info("Timer initialized");

    return 0;
}
static int init_epoll(LightingContext *ctx)
{
    struct epoll_event event = {0};

    /* Create epoll instance */
    ctx->epoll_fd = epoll_create1(EPOLL_CLOEXEC);

    if (ctx->epoll_fd < 0)
    {
        logger_error("epoll_create1 failed");
        return -1;
    }

    /* Register IPC receiver */
    event.events = EPOLLIN;
    event.data.fd = ctx->ipc_fd;

    if (epoll_ctl(ctx->epoll_fd, EPOLL_CTL_ADD,
                  ctx->ipc_fd, &event) < 0)
    {
        logger_error("Failed to register IPC receiver");
        return -1;
    }

    /* Register timerfd */
    event.events = EPOLLIN;
    event.data.fd = ctx->timer_fd;

    if (epoll_ctl(ctx->epoll_fd, EPOLL_CTL_ADD,
                  ctx->timer_fd, &event) < 0)
    {
        logger_error("Failed to register timer");
        return -1;
    }

    logger_info("epoll initialized successfully");

    return 0;
}
static int cleanup_resources(LightingContext *ctx)
{
    int result = 0;

    /* Release hardware PWM */
    if (ctx->led1.handle != NULL)
    {
        if (pwm_hal_close(&ctx->led1) != 0)
        {
            logger_error("Failed to close LED1 PWM");
            result = -1;
        }
    }

    if (ctx->led2.handle != NULL)
    {
        if (pwm_hal_close(&ctx->led2) != 0)
        {
            logger_error("Failed to close LED2 PWM");
            result = -1;
        }
    }

    /* Close epoll */
    if (ctx->epoll_fd >= 0)
    {
        close(ctx->epoll_fd);
        ctx->epoll_fd = -1;
    }

    /* Close timerfd */
    if (ctx->timer_fd >= 0)
    {
        close(ctx->timer_fd);
        ctx->timer_fd = -1;
    }

    /* Close IPC receiver */
    if (ctx->ipc_fd >= 0)
    {
        ipc_receiver_close(ctx->ipc_fd);
        ctx->ipc_fd = -1;
    }

    return result;
}
static int handle_ipc_event(LightingContext *ctx)
{
    IpcEvent event;

    if (ipc_receive_event(ctx->ipc_fd, &event) != 0)
    {
        if (errno == EAGAIN || errno == EWOULDBLOCK ||
            errno == EINTR)
        {
            return 0;
        }

        if (errno == EBADMSG)
        {
            logger_warning("Invalid IPC message");
            return 0;
        }

        logger_error("Failed to receive IPC event");
        return -1;
    }

    /* Refresh timestamp for every valid PIR report */
    if (event == IPC_MOTION_DETECTED ||
        event == IPC_MOTION_INACTIVE)
    {
        int64_t now = timing_now_ms();

        ctx->pir_rx_ms = now > 0 ? now : 0;
    }

    switch (event)
    {
        case IPC_MOTION_DETECTED:

            /* Ignore repeated active reports */
            if (ctx->last_pir_state == PIR_ACTIVE)
                return 0;

            logger_info("Motion event received");

            if (stop_timer(ctx->timer_fd) != 0)
                return -1;

            if (ctx->current_state != LIGHT_ON)
            {
                if (set_light_state(&ctx->led1,
                                    &ctx->led2,
                                    LIGHT_ON,
                                    &ctx->config) != 0)
                {
                    return -1;
                }

                ctx->current_state = LIGHT_ON;
            }

            ctx->last_pir_state = PIR_ACTIVE;

            break;

        case IPC_MOTION_INACTIVE:

            /* Ignore repeated inactive reports */
            if (ctx->last_pir_state == PIR_INACTIVE)
                return 0;

            logger_info("Inactive event received");

            if (ctx->current_state == LIGHT_ON)
            {
                if (start_timer(ctx->timer_fd,
                                ctx->config.inactivity_timeout_sec) != 0)
                {
                    return -1;
                }
            }

            ctx->last_pir_state = PIR_INACTIVE;

            break;
    }

    return 0;
}
static int handle_timer_event(LightingContext *ctx)
{
    uint64_t expirations;
    ssize_t bytes_read;

    bytes_read = read(ctx->timer_fd,
                      &expirations,
                      sizeof(expirations));

    if (bytes_read < 0)
    {
        if (errno == EAGAIN || errno == EWOULDBLOCK ||
            errno == EINTR)
        {
            return 0;
        }

        logger_error("Failed to read timer");
        return -1;
    }

    if (bytes_read != sizeof(expirations))
    {
        logger_error("Invalid timer read");
        return -1;
    }
        switch (ctx->current_state)
    {
        case LIGHT_ON:

            if (set_light_state(&ctx->led1,
                                &ctx->led2,
                                LIGHT_DIM,
                                &ctx->config) != 0)
            {
                return -1;
            }

            ctx->current_state = LIGHT_DIM;

            if (start_timer(ctx->timer_fd,
                            ctx->config.dim_duration_sec) != 0)
            {
                return -1;
            }

            break;

        case LIGHT_DIM:

            if (set_light_state(&ctx->led1,
                                &ctx->led2,
                                LIGHT_OFF,
                                &ctx->config) != 0)
            {
                return -1;
            }

            ctx->current_state = LIGHT_OFF;

            break;

        case LIGHT_OFF:

            break;
    }

    return 0;
}
/* Publish lighting and PIR runtime information */
static void publish_lighting(LightingContext *ctx)
{
    int64_t now = timing_now_ms();

    char data[224];

    /* Convert lighting state to readable text */
    const char *light =
        ctx->current_state == LIGHT_ON ? "ON" :
        ctx->current_state == LIGHT_DIM ? "DIM" :
        "OFF";

    /* Determine the commanded brightness */
    unsigned int level =
        ctx->current_state == LIGHT_ON ? BRIGHTNESS_FULL :
        ctx->current_state == LIGHT_DIM ?
        ctx->config.dim_brightness_percent :
        BRIGHTNESS_OFF;

    /* Convert PIR state to readable text */
    const char *pir =
        ctx->last_pir_state == PIR_ACTIVE ? "ACTIVE" :
        ctx->last_pir_state == PIR_INACTIVE ? "INACTIVE" :
        "UNKNOWN";

    /* Build the runtime state snapshot */
    int n = snprintf(data, sizeof(data),
                     "light=%s\n"
                     "brightness=%u\n"
                     "pir=%s\n"
                     "pir_rx_ms=%lld\n"
                     "last_update_ms=%lld\n"
                     "pid=%ld\n",
                     light,
                     level,
                     pir,
                     (long long)ctx->pir_rx_ms,
                     (long long)now,
                     (long)getpid());

    /* Publish the snapshot atomically */
    int failed =
        now < 0 ||
        n < 0 ||
        (size_t)n >= sizeof(data) ||
        runtime_state_write(
            "/run/smart-room/lighting.state",
            data) != 0;

    /* Report failures only when the status changes */
    if (failed && !ctx->publish_failed)
        logger_warning("Could not publish lighting state");

    if (!failed && ctx->publish_failed)
        logger_info("Lighting state publication recovered");

    ctx->publish_failed = failed;
}
static int run_event_loop(LightingContext *ctx)
{
    struct epoll_event events[MAX_EVENTS];
    int ready;

    logger_info("Lighting event loop started");

    publish_lighting(ctx);

    while (!signals_stop_requested())
    {
        ready = epoll_wait(ctx->epoll_fd,
                           events,
                           MAX_EVENTS,
                           TIMEOUT_MS);

        if (ready < 0)
        {
            if (errno == EINTR)
                continue;

            logger_error("epoll_wait failed");
            return EXIT_FAILURE;
        }

        if (signals_stop_requested())
            break;
                /* Handle IPC events first */
        for (int i = 0; i < ready; i++)
        {
            if (events[i].events & (EPOLLERR | EPOLLHUP))
            {
                logger_error("epoll descriptor error");
                return EXIT_FAILURE;
            }

            if (events[i].data.fd == ctx->ipc_fd)
            {
                if (handle_ipc_event(ctx) != 0)
                    return EXIT_FAILURE;
            }
        }
                /* Handle timer events */
        for (int i = 0; i < ready; i++)
        {
            if (events[i].data.fd == ctx->timer_fd)
            {
                if (handle_timer_event(ctx) != 0)
                    return EXIT_FAILURE;
            }
        }

        /* Publish the latest lighting status */
        publish_lighting(ctx);
    }

    return EXIT_SUCCESS;
}
int main(void)
{
    LightingContext ctx = {
        .current_state = LIGHT_OFF,
        .last_pir_state = PIR_UNKNOWN,
        .ipc_fd = -1,
        .timer_fd = -1,
        .epoll_fd = -1
    };

    int result = EXIT_FAILURE;

    logger_init("lightingd");
    logger_info("lightingd started");

    if (init_config(&ctx) != 0)
        goto cleanup;

    if (signals_init() != 0)
    {
        logger_error("Signal configuration failed");
        goto cleanup;
    }

    if (init_ipc(&ctx) != 0)
        goto cleanup;


    if (init_pwm(&ctx) != 0)
        goto cleanup;


    if (init_timer(&ctx) != 0)
        goto cleanup;

    if (init_epoll(&ctx) != 0)
        goto cleanup;


    result = run_event_loop(&ctx);

    cleanup:
        if (cleanup_resources(&ctx) != 0)
            result = EXIT_FAILURE;

        logger_info("lightingd stopped");
        logger_close();

        return result;
}




