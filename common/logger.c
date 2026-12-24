#include <syslog.h>
#include <string.h>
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

void logger_warning_errno(const char *message, int error_code)
{
    syslog(LOG_WARNING, "%s: %s (%d)",
           message,
           strerror(error_code),
           error_code);
}

void logger_error(const char *message)
{
    syslog(LOG_ERR, "%s", message);
}

void logger_error_errno(const char *message, int error_code)
{
    syslog(LOG_ERR, "%s: %s (%d)",
           message,
           strerror(error_code),
           error_code);
}

void logger_close(void)
{
    closelog();
}
