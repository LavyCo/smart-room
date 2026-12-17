#include "logger.h"

int main(void)
{
    logger_init("temperatured");
    logger_info("temperatured started");
    logger_close();

    return 0;
}