#include <stdbool.h>
#include <stddef.h>
#include <sys/timerfd.h>
#include <time.h>
#include <sys/epoll.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>

#include "signals.h"
#include "logger.h"
#include "config.h"
#include "bme280.h"
#include "gpio_hal.h"
#include "timing.h"
#include "runtime_state.h"
#include "control.h"


#define MAX_EVENTS 2
#define TIMEOUT_MS 1000

typedef struct
{
    SmartRoomConfig config;

    Bme280Handle sensor;
    GpioHandle relay;

    bool fan_on;
    bool sensor_failed;
    bool publish_failed;

    /* Fan operating mode */
    ControlMode mode;

    /* Requested manual fan state */
    bool manual_fan_on;

    /* Manual control server */
    ControlServer control;

    unsigned int read_errors;

    int timer_fd;
    int epoll_fd;

} TemperatureContext;



static bool fan_should_run(double temperature,
                           bool fan_on,
                           const SmartRoomConfig *config)
{
    if (temperature >= config->temperature_high)
        return true;

    if (temperature <= config->temperature_low)
        return false;

    return fan_on;
}

static int set_fan_state(GpioHandle *relay,
                         bool *fan_on,
                         bool desired_on)
{
    if (*fan_on == desired_on)
        return 0;

    if (gpio_write(relay, desired_on ? 1 : 0) != 0)
    {
        logger_error("Failed to write fan relay GPIO");
        return -1;
    }

    *fan_on = desired_on;

    return 0;
}
static int update_temperature(TemperatureContext *ctx)
{
    double t = 0;
    int err = 0;

    const char *reason = "fail_safe";
    bool on = true;

    char value[32] = "unavailable";
    char state[320];

    /* Initialize or read the temperature sensor */
    errno = 0;

    if (ctx->sensor.fd < 0 &&
        bme280_init(&ctx->sensor) != 0)
    {
        err = errno ? errno : EIO;
    }
    else if (bme280_read_temperature(&ctx->sensor, &t) < 0)
    {
        err = errno ? errno : EIO;
        bme280_close(&ctx->sensor);
    }

    /* Handle sensor failure or recovery */
    if (err)
    {
        ctx->read_errors++;

        if (!ctx->sensor_failed)
        {
            logger_warning_errno(
                "Temperature unavailable - forcing fan ON",
                err);
        }

        ctx->sensor_failed = true;
    }
    else
    {
        if (ctx->sensor_failed)
            logger_info("Temperature sensor recovered");

        ctx->sensor_failed = false;

        /* Select manual or automatic fan control */
        if (ctx->mode == CONTROL_MODE_MANUAL)
        {
            on = ctx->manual_fan_on;
            reason = "manual";
        }
        else
        {
            on = fan_should_run(t,
                                ctx->fan_on,
                                &ctx->config);

            if (t >= ctx->config.temperature_high)
                reason = "high_temperature";
            else if (t <= ctx->config.temperature_low)
                reason = "low_temperature";
            else
                reason = "hysteresis";
        }

        snprintf(value, sizeof(value), "%.2f", t);
    }

    /* Apply fan control */
    if (set_fan_state(&ctx->relay,
                      &ctx->fan_on,
                      on) != 0)
    {
        return -1;
    }

    /* Publish the current runtime state */
    int64_t now = timing_now_ms();
    const char *mode =
    ctx->mode == CONTROL_MODE_MANUAL
    ? "MANUAL"
    : "AUTO";

    int n = snprintf(state, sizeof(state),
        "temperature=%s\n"
        "sensor_ok=%d\n"
        "fan_on=%d\n"
        "fan_reason=%s\n"
        "read_errors=%u\n"
        "last_error=%d\n"
        "last_update_ms=%lld\n"
        "interval_sec=%d\n"
        "pid=%ld\n"
        "mode=%s\n",
        value,
        !err,
        ctx->fan_on,
        reason,
        ctx->read_errors,
        err,
        (long long)now,
        ctx->config.temperature_interval_sec,
        (long)getpid(),
        mode);

    bool failed =
        now < 0 ||
        n < 0 ||
        (size_t)n >= sizeof(state) ||
        runtime_state_write(
            "/run/smart-room/temperature.state",
            state) < 0;

    if (failed && !ctx->publish_failed)
        logger_warning("Temperature state publication failed");

    ctx->publish_failed = failed;

    return 0;
}
/* Apply a validated fan control request */
static ControlResult apply_fan_command(
    TemperatureContext *ctx,
    const ControlRequest *request)
{
    ControlMode previous_mode = ctx->mode;
    bool previous_manual = ctx->manual_fan_on;

    switch (request->command)
    {
        case CONTROL_SET_AUTO:

            ctx->mode = CONTROL_MODE_AUTO;
            break;

        case CONTROL_SET_FAN:

            ctx->mode = CONTROL_MODE_MANUAL;
            ctx->manual_fan_on = request->value != 0;
            break;

        default:

            return CONTROL_INVALID_COMMAND;
    }

    /* Read the sensor and apply the requested mode */
    if (update_temperature(ctx) != 0)
    {
        ctx->mode = previous_mode;
        ctx->manual_fan_on = previous_manual;

        return CONTROL_HARDWARE_ERROR;
    }

    /* Reject manual OFF while the sensor is unavailable */
    if (ctx->sensor_failed &&
        request->command == CONTROL_SET_FAN &&
        request->value == 0)
    {
        ctx->mode = previous_mode;
        ctx->manual_fan_on = previous_manual;

        logger_warning("Fan OFF blocked by fail-safe");

        if (update_temperature(ctx) != 0)
            return CONTROL_HARDWARE_ERROR;

        return CONTROL_SAFETY_OVERRIDE;
    }

    if (ctx->mode != previous_mode)
    {
        if (ctx->mode == CONTROL_MODE_MANUAL)
            logger_info("Fan switched to MANUAL mode");
        else
            logger_info("Fan switched to AUTO mode");
    }

    return CONTROL_OK;
}
/* Receive and execute a fan control request */
static int handle_control_event(TemperatureContext *ctx)
{
    ControlRequest request;
    ControlResponse response;
    ControlPeer peer;
    ControlResult result;

    int received;

    received = control_server_receive(&ctx->control,
                                      &request,
                                      &peer);

    if (received == 0)
        return 0;

    if (received < 0)
    {
        if (errno == EBADMSG)
        {
            logger_warning("Malformed fan control request");
            return 0;
        }

        logger_error("Failed to receive fan control request");
        return -1;
    }

    result = control_validate_request(&request);

    if (result == CONTROL_OK)
        result = apply_fan_command(ctx, &request);

    response.version = CONTROL_VERSION;
    response.result = result;
    response.mode = ctx->mode;
    response.value = ctx->fan_on ? 1 : 0;

    if (control_server_reply(&ctx->control,
                             &peer,
                             &response) != 0)
    {
        logger_warning("Failed to send fan control response");
    }

    if (result == CONTROL_HARDWARE_ERROR)
    {
        logger_error("Fan control hardware failure");
        return -1;
    }

    return 0;
}
static int init_hardware(TemperatureContext *ctx)
{
    if (gpio_init_output(&ctx->relay,
                         RELAY_GPIO, 0) != 0)
    {
        logger_error("Failed to initialize fan relay");
        return -1;
    }

    ctx->fan_on = false;

    return update_temperature(ctx);
}

static int init_timer(TemperatureContext *ctx)
{
    struct itimerspec timer = {0};

    int interval = ctx->config.temperature_interval_sec;

    if (interval <= 0)
    {
        logger_error("Invalid temperature interval");
        return -1;
    }

    ctx->timer_fd = timerfd_create(
        CLOCK_MONOTONIC,
        TFD_NONBLOCK | TFD_CLOEXEC);

    if (ctx->timer_fd < 0)
    {
        logger_error("Failed to create temperature timer");
        return -1;
    }

    timer.it_value.tv_sec = interval;
    timer.it_interval.tv_sec = interval;

    if (timerfd_settime(ctx->timer_fd,
                        0, &timer, NULL) < 0)
    {
        logger_error("Failed to start temperature timer");
        return -1;
    }

    logger_info("Temperature timer initialized");

    return 0;
}
static int init_epoll(TemperatureContext *ctx)
{
    struct epoll_event event = {0};

    ctx->epoll_fd = epoll_create1(EPOLL_CLOEXEC);

    if (ctx->epoll_fd < 0)
    {
        logger_error("Failed to create epoll instance");
        return -1;
    }

    event.events = EPOLLIN;
    event.data.fd = ctx->timer_fd;

    if (epoll_ctl(ctx->epoll_fd,
                  EPOLL_CTL_ADD,
                  ctx->timer_fd,
                  &event) < 0)
    {
        logger_error("Failed to add timer to epoll");
        return -1;
    }
    /* Register the fan control socket */
    event.events = EPOLLIN;
    event.data.fd = ctx->control.socket_fd;

    if (epoll_ctl(ctx->epoll_fd,
                  EPOLL_CTL_ADD,
                  ctx->control.socket_fd,
                  &event) < 0)
    {
        logger_error("Failed to register fan control socket");
        return -1;
    }

    logger_info("Epoll initialized successfully");

    return 0;
}
static int handle_timer_event(TemperatureContext *ctx)
{
    uint64_t expirations;
    ssize_t bytes;

    do
    {
        bytes = read(ctx->timer_fd,
                     &expirations,
                     sizeof(expirations));

    } while (bytes < 0 && errno == EINTR);

    if (bytes < 0 && errno == EAGAIN)
        return 0;

    if (bytes != sizeof(expirations))
    {
        logger_error("Failed to read timer event");
        return -1;
    }

    return update_temperature(ctx);
}
static int run_event_loop(TemperatureContext *ctx)
{
    struct epoll_event events[MAX_EVENTS];
    int ready;

    logger_info("Temperature event loop started");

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

        if (ready == 0)
            continue;

        for (int i = 0; i < ready; i++)
        {
            if (events[i].events & (EPOLLERR | EPOLLHUP))
            {
                logger_error("Epoll event error");
                return EXIT_FAILURE;
            }

            if (events[i].data.fd == ctx->timer_fd &&
                (events[i].events & EPOLLIN))
            {
                if (handle_timer_event(ctx) != 0)
                    return EXIT_FAILURE;
            }
            else if (events[i].data.fd ==
                ctx->control.socket_fd &&
                (events[i].events & EPOLLIN))
            {
                if (handle_control_event(ctx) != 0)
                    return EXIT_FAILURE;
            }
        }
    }

    logger_info("Temperature event loop stopped");

    return EXIT_SUCCESS;
}
static int cleanup_resources(TemperatureContext *ctx)
{
    int result = 0;
     /* Release the fan control socket */
    control_server_close(&ctx->control);

    if (ctx->epoll_fd >= 0)
    {
        if (close(ctx->epoll_fd) < 0)
        {
            logger_error("Failed to close epoll");
            result = -1;
        }

        ctx->epoll_fd = -1;
    }

    if (ctx->timer_fd >= 0)
    {
        if (close(ctx->timer_fd) < 0)
        {
            logger_error("Failed to close timer");
            result = -1;
        }

        ctx->timer_fd = -1;
    }

    if (ctx->sensor.fd >= 0)
        bme280_close(&ctx->sensor);

    if (ctx->relay.line != NULL)
    {
        if (gpio_write(&ctx->relay, 0) != 0)
        {
            logger_error("Failed to turn fan OFF");
            result = -1;
        }

        gpio_close(&ctx->relay);

        ctx->fan_on = false;
    }

    return result;
}
int main(void)
{
    TemperatureContext ctx = {
        .sensor.fd = -1,
        .fan_on = false,
        .mode = CONTROL_MODE_AUTO,
        .manual_fan_on = false,

        .control = {
            .socket_fd = -1,
            .lock_fd = -1
        },

        .timer_fd = -1,
        .epoll_fd = -1
    };

    int result = EXIT_FAILURE;

    logger_init("temperatured");
    logger_info("temperatured started");

    if (config_load(CONFIG_PATH, &ctx.config) != 0)
    {
        logger_error("Failed to load configuration");
        goto cleanup;
    }

    if (signals_init() != 0)
    {
        logger_error("Signal configuration failed");
        goto cleanup;
    }

    if (init_hardware(&ctx) != 0)
        goto cleanup;

    if (init_timer(&ctx) != 0)
        goto cleanup;

    if (control_server_init(&ctx.control,
                            TEMPERATURE_CONTROL_PATH) != 0)
    {
        logger_error("Failed to initialize fan control socket");
        goto cleanup;
    }

    logger_info("Fan control socket initialized");

    if (init_epoll(&ctx) != 0)
        goto cleanup;



    result = run_event_loop(&ctx);

cleanup:

    if (cleanup_resources(&ctx) != 0)
        result = EXIT_FAILURE;

    logger_info("temperatured stopped");
    logger_close();

    return result;
}