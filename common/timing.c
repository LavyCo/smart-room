#include <time.h>
#include <errno.h>
#include "timing.h"

int64_t timing_now_ms(void)
{
    struct timespec ts;

    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return -1;

    return (int64_t)ts.tv_sec * 1000 +
           ts.tv_nsec / 1000000;
}

int timing_sleep_ms(unsigned int ms)
{
    struct timespec ts;

    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;

    while (nanosleep(&ts, &ts) != 0)
    {
        if (errno != EINTR)
            return -1;
    }

    return 0;
}