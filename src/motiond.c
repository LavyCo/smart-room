#include "logger.h"

int main(void)
{
    logger_init("motiond");
    logger_info("motiond started");
    logger_close();

    return 0;
}