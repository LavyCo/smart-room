#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "runtime_state.h"

int runtime_state_write(const char *path, const char *data)
{
    char tmp[256];

    if (!path || !*path || !data) {
        errno = EINVAL;
        return -1;
    }

    int n = snprintf(tmp, sizeof(tmp),
                     "%s.tmp.XXXXXX", path);

    if (n < 0 || (size_t)n >= sizeof(tmp)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    int fd = mkstemp(tmp);

    if (fd < 0)
        return -1;

    size_t left = strlen(data);
    int error = 0;

    while (left > 0) {
        ssize_t written = write(fd, data, left);

        if (written < 0 && errno == EINTR)
            continue;

        if (written <= 0) {
            error = written < 0 ? errno : EIO;
            break;
        }

        data += written;
        left -= (size_t)written;
    }

    if (close(fd) < 0 && !error)
        error = errno;

    if (!error && rename(tmp, path) == 0)
        return 0;

    if (!error)
        error = errno;

    unlink(tmp);

    errno = error;

    return -1;
}
