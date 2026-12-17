#include <syslog.h>
#include "logger.h"

void logger_init(const char *name)
{
    openlog(name, LOG_PID | LOG_PERROR, LOG_DAEMON);
}

void logger_info(const char *message)
{
    syslog(LOG_INFO, "%s", message);
}

void logger_warning(const char *message)
{
    syslog(LOG_WARNING, "%s", message);
}

void logger_error(const char *message)
{
    syslog(LOG_ERR, "%s", message);
}

void logger_close(void)
{
    closelog();
}
