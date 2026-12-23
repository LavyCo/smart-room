#ifndef SIGNALS_H
#define SIGNALS_H

#include <stdbool.h>

int signals_init(void);

bool signals_stop_requested(void);

#endif