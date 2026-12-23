#include <signal.h>
#include <stddef.h>

#include "signals.h"

static volatile sig_atomic_t stop_requested = 0;

static void signal_handler(int signum)
{
    (void)signum;

    stop_requested = 1;
}

int signals_init(void)
{
    struct sigaction sa = {0};

    sa.sa_handler = signal_handler;

    if (sigemptyset(&sa.sa_mask) < 0)
        return -1;

    if (sigaction(SIGINT, &sa, NULL) < 0 ||
        sigaction(SIGTERM, &sa, NULL) < 0)
    {
        return -1;
    }

    return 0;
}

bool signals_stop_requested(void)
{
    return stop_requested != 0;
}