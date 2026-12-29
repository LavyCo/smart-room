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
#include "control.h"


#define MAX_EVENTS 3
#define TIMEOUT_MS 1000
#define PIR_FRESHNESS_MS 3000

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

    /* Lighting operating mode */
    ControlMode mode;

    /* Last successfully commanded brightness */
    unsigned int brightness;

    /* Manual control server */
    ControlServer control;

    /* Runtime monitoring */
    int64_t pir_rx_ms;
    int publish_failed;

    int ipc_fd;
    int timer_fd;
    int epoll_fd;

} LightingContext;


/* Apply brightness to both LEDs */
static int apply_brightness(LightingContext *ctx,
                            unsigned int brightness)
{
    LightState state;

    /* Validate brightness range */
    if (brightness > BRIGHTNESS_FULL)
    {
        logger_error("Invalid lighting brightness");
        return -1;
    }

    /* Determine the corresponding lighting state */
    if (brightness == BRIGHTNESS_OFF)
        state = LIGHT_OFF;
    else if (brightness == BRIGHTNESS_FULL)
        state = LIGHT_ON;
    else
        state = LIGHT_DIM;

    /* Apply brightness to LED1 */
    if (pwm_hal_set_brightness(&ctx->led1,
                               brightness) != 0)
    {
        logger_error("Failed to set LED1 brightness");
        return -1;
    }

    /* Apply brightness to LED2 */
    if (pwm_hal_set_brightness(&ctx->led2,
                               brightness) != 0)
    {
        logger_error("Failed to set LED2 brightness");

        /* Attempt to restore the previous LED1 brightness */
        if (pwm_hal_set_brightness(&ctx->led1,
                                   ctx->brightness) != 0)
        {
            logger_error("Failed to restore LED1 brightness");
        }

        return -1;
    }

    /* Update software state after both operations succeed */
    ctx->brightness = brightness;
    ctx->current_state = state;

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

/* Apply an automatic lighting state */
static int set_light_state(LightingContext *ctx,
                           LightState state)
{
    switch (state)
    {
        case LIGHT_OFF:
            return apply_brightness(ctx,
                                    BRIGHTNESS_OFF);

        case LIGHT_ON:
            return apply_brightness(ctx,
                                    BRIGHTNESS_FULL);

        case LIGHT_DIM:
            return apply_brightness(
                ctx,
                ctx->config.dim_brightness_percent);

        default:
            logger_error("Invalid lighting state");
            return -1;
    }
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

    if (set_light_state(ctx, ctx->current_state) != 0)
        return -1;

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
/* Initialize the manual control socket */
static int init_control(LightingContext *ctx)
{
    if (control_server_init(&ctx->control,
                            LIGHTING_CONTROL_PATH) != 0)
    {
        logger_error("Failed to initialize lighting control socket");
        return -1;
    }

    logger_info("Lighting control socket initialized");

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
    /* Register the lighting control socket */
    event.events = EPOLLIN;
    event.data.fd = ctx->control.socket_fd;

    if (epoll_ctl(ctx->epoll_fd,
                  EPOLL_CTL_ADD,
                  ctx->control.socket_fd,
                  &event) < 0)
    {
        logger_error("Failed to register lighting control socket");
        return -1;
    }

    logger_info("epoll initialized successfully");

    return 0;
}
static int cleanup_resources(LightingContext *ctx)
{
    int result = 0;
    /* Release the control socket and its lock */
    control_server_close(&ctx->control);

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
/* Apply manual lighting control */
static ControlResult set_manual_brightness(
    LightingContext *ctx,
    unsigned int brightness)
{
    /* Stop any pending automatic transition */
    if (stop_timer(ctx->timer_fd) != 0)
    {
        logger_error("Failed to stop automatic lighting timer");
        return CONTROL_HARDWARE_ERROR;
    }

    /* Apply the requested brightness */
    if (apply_brightness(ctx, brightness) != 0)
    {
        logger_error("Failed to apply manual brightness");
        return CONTROL_HARDWARE_ERROR;
    }

    /* Enter manual mode after successful application */
    if (ctx->mode != CONTROL_MODE_MANUAL)
    {
        logger_info("Lighting switched to MANUAL mode");
    }

    ctx->mode = CONTROL_MODE_MANUAL;

    return CONTROL_OK;
}
/* Restore automatic lighting control */
static ControlResult set_automatic_mode(
    LightingContext *ctx)
{
    int64_t now;
    int pir_fresh;
    LightState target;

    /* Preserve an existing automatic countdown */
    if (ctx->mode == CONTROL_MODE_AUTO)
        return CONTROL_OK;

    now = timing_now_ms();

    if (now < 0)
    {
        logger_error("Failed to read monotonic time");
        return CONTROL_HARDWARE_ERROR;
    }

    /* Check the age of the latest PIR report */
    pir_fresh =
        ctx->pir_rx_ms > 0 &&
        now >= ctx->pir_rx_ms &&
        now - ctx->pir_rx_ms <= PIR_FRESHNESS_MS;

    /* Discard outdated PIR information */
    if (!pir_fresh)
    {
        ctx->last_pir_state = PIR_UNKNOWN;
        ctx->pir_rx_ms = 0;
    }

    /* Restore lighting according to the current PIR state */
    target = ctx->last_pir_state == PIR_ACTIVE
             ? LIGHT_ON
             : LIGHT_OFF;

    if (stop_timer(ctx->timer_fd) != 0)
        return CONTROL_HARDWARE_ERROR;

    if (set_light_state(ctx, target) != 0)
        return CONTROL_HARDWARE_ERROR;

    ctx->mode = CONTROL_MODE_AUTO;

    logger_info("Lighting switched to AUTO mode");

    return CONTROL_OK;
}
/* Receive and execute a lighting control request */
static int handle_control_event(LightingContext *ctx)
{
    ControlRequest request;
    ControlResponse response;
    ControlPeer peer;
    ControlResult result;

    int received;

    /* Receive a request from the control socket */
    received = control_server_receive(&ctx->control,
                                      &request,
                                      &peer);

    if (received == 0)
        return 0;

    if (received < 0)
    {
        if (errno == EBADMSG)
        {
            logger_warning("Malformed lighting control request");
            return 0;
        }

        logger_error("Failed to receive lighting control request");
        return -1;
    }

    /* Validate the protocol and command value */
    result = control_validate_request(&request);

    if (result == CONTROL_OK)
    {
        switch (request.command)
        {
            case CONTROL_SET_AUTO:

                result = set_automatic_mode(ctx);

                break;

            case CONTROL_SET_BRIGHTNESS:

                result = set_manual_brightness(
                    ctx,
                    request.value);

                break;

            default:

                result = CONTROL_INVALID_COMMAND;

                break;
        }
    }

    /* Report the current commanded state */
    response.version = CONTROL_VERSION;
    response.result = result;
    response.mode = ctx->mode;
    response.value = (uint8_t)ctx->brightness;

    /* A disconnected client must not stop lighting */
    if (control_server_reply(&ctx->control,
                             &peer,
                             &response) != 0)
    {
        logger_warning("Failed to send lighting control response");
    }

    /* Allow Monit to recover from an uncertain hardware state */
    if (result == CONTROL_HARDWARE_ERROR)
    {
        logger_error("Lighting control hardware failure");
        return -1;
    }

    return 0;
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

        /* Keep monitoring PIR without changing manual lighting */
        if (ctx->mode == CONTROL_MODE_MANUAL)
        {
            ctx->last_pir_state =
                event == IPC_MOTION_DETECTED
                ? PIR_ACTIVE
                : PIR_INACTIVE;

            return 0;
        }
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
                if (set_light_state(ctx, LIGHT_ON) != 0)
                    return -1;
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
    /* Ignore automatic transitions during manual control */
    if (ctx->mode == CONTROL_MODE_MANUAL)
        return 0;
    switch (ctx->current_state)
    {
        case LIGHT_ON:

            if (set_light_state(ctx, LIGHT_DIM) != 0)
                return -1;

            if (start_timer(ctx->timer_fd,
                            ctx->config.dim_duration_sec) != 0)
            {
                return -1;
            }

            break;

        case LIGHT_DIM:

            if (set_light_state(ctx, LIGHT_OFF) != 0)
                return -1;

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

    /* Report the last successfully commanded brightness */
    unsigned int level = ctx->brightness;

    /* Convert PIR state to readable text */
    const char *pir =
        ctx->last_pir_state == PIR_ACTIVE ? "ACTIVE" :
        ctx->last_pir_state == PIR_INACTIVE ? "INACTIVE" :
        "UNKNOWN";

        /* Convert operating mode to readable text */
    const char *mode =
        ctx->mode == CONTROL_MODE_MANUAL
        ? "MANUAL"
        : "AUTO";

        /* Build the runtime state snapshot */
    int n = snprintf(data, sizeof(data),
                     "light=%s\n"
                     "brightness=%u\n"
                     "pir=%s\n"
                     "pir_rx_ms=%lld\n"
                     "last_update_ms=%lld\n"
                     "pid=%ld\n"
                     "mode=%s\n",
                     light,
                     level,
                     pir,
                     (long long)ctx->pir_rx_ms,
                     (long long)now,
                     (long)getpid(),
                     mode);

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

        /* Check descriptor errors */
        for (int i = 0; i < ready; i++)
        {
            if (events[i].events & (EPOLLERR | EPOLLHUP))
            {
                logger_error("epoll descriptor error");
                return EXIT_FAILURE;
            }
        }

        /* Process PIR reports first */
        for (int i = 0; i < ready; i++)
        {
            if (events[i].data.fd == ctx->ipc_fd)
            {
                if (handle_ipc_event(ctx) != 0)
                    return EXIT_FAILURE;
            }
        }

        /* Process user control requests */
        for (int i = 0; i < ready; i++)
        {
            if (events[i].data.fd == ctx->control.socket_fd)
            {
                if (handle_control_event(ctx) != 0)
                    return EXIT_FAILURE;
            }
        }

        /* Process automatic timer transitions */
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
        .mode = CONTROL_MODE_AUTO,
        .brightness = BRIGHTNESS_OFF,

        .control = {
            .socket_fd = -1,
            .lock_fd = -1
        },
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

    if (init_control(&ctx) != 0)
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




