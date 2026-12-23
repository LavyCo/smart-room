#include <stdbool.h>
#include <stddef.h>
#include <sys/timerfd.h>
#include <time.h>
#include <sys/epoll.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>

#include "signals.h"
#include "logger.h"
#include "config.h"
#include "bme280.h"
#include "gpio_hal.h"


#define MAX_EVENTS 1
#define TIMEOUT_MS 1000

typedef struct
{
    SmartRoomConfig config;

    Bme280Handle sensor;
    GpioHandle relay;

    bool fan_on;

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
static bool get_fan_decision(Bme280Handle *sensor,
                             bool fan_on,
                             const SmartRoomConfig *config)
{
    double temperature;

    if (bme280_read_temperature(sensor, &temperature) < 0)
    {
        logger_warning("Temperature read failed - forcing fan ON");

        bme280_close(sensor);

        return true;
    }

    return fan_should_run(temperature, fan_on, config);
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
static int init_hardware(TemperatureContext *ctx)
{
    if (gpio_init_output(&ctx->relay,
                         RELAY_GPIO, 0) != 0)
    {
        logger_error("Failed to initialize fan relay");
        return -1;
    }

    ctx->fan_on = false;

    if (bme280_init(&ctx->sensor) != 0)
    {
        logger_warning("BME280 init failed - requesting fan ON");

        return set_fan_state(&ctx->relay,
                             &ctx->fan_on,
                             true);
    }

    return 0;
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

    logger_info("Epoll initialized successfully");

    return 0;
}
static int handle_timer_event(TemperatureContext *ctx)
{
    uint64_t expirations;
    ssize_t bytes;
    bool desired_on;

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

    if (ctx->sensor.fd < 0)
    {
        if (bme280_init(&ctx->sensor) != 0)
        {
            logger_warning("Sensor unavailable - keeping fan ON");

            return set_fan_state(&ctx->relay,
                                 &ctx->fan_on,
                                 true);
        }

        logger_info("Temperature sensor recovered");
    }

    desired_on = get_fan_decision(&ctx->sensor,
                                  ctx->fan_on,
                                  &ctx->config);

    return set_fan_state(&ctx->relay,
                         &ctx->fan_on,
                         desired_on);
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
        }
    }

    logger_info("Temperature event loop stopped");

    return EXIT_SUCCESS;
}
static int cleanup_resources(TemperatureContext *ctx)
{
    int result = 0;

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

    if (init_epoll(&ctx) != 0)
        goto cleanup;

    if (ctx.sensor.fd >= 0)
    {
        bool desired_on = get_fan_decision(
            &ctx.sensor,
            ctx.fan_on,
            &ctx.config);

        if (set_fan_state(&ctx.relay,
                          &ctx.fan_on,
                          desired_on) != 0)
        {
            goto cleanup;
        }
    }

    result = run_event_loop(&ctx);

cleanup:

    if (cleanup_resources(&ctx) != 0)
        result = EXIT_FAILURE;

    logger_info("temperatured stopped");
    logger_close();

    return result;
}