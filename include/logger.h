#ifndef LOGGER_H
#define LOGGER_H

void logger_init(const char *name);
void logger_info(const char *message);
void logger_warning(const char *message);
void logger_warning_errno(const char *message, int error_code);
void logger_error(const char *message);
void logger_error_errno(const char *message, int error_code);
void logger_close(void);

#endif
