#include <stdio.h>
#include <inttypes.h>
#include "timing.h"

int main(void)
{
    int64_t start;
    int64_t end;

    start = timing_now_ms();

    if (start < 0)
        return 1;

    printf("Waiting 2000 ms...\n");

    if (timing_sleep_ms(2000) != 0)
        return 1;

    end = timing_now_ms();

    if (end < 0)
        return 1;

    printf("Elapsed time: %" PRId64 " ms\n", end - start);

    return 0;
}