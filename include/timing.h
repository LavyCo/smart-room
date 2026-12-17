#ifndef TIMING_H
#define TIMING_H

#include <stdint.h>

int64_t timing_now_ms(void);
int timing_sleep_ms(unsigned int ms);

#endif