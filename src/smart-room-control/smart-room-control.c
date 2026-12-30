#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <errno.h>
#include <unistd.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>

#include "control.h"
#include "timing.h"

/* Client exit codes */
enum
{
    EXIT_CONTROL_OK = 0,
    EXIT_USAGE_ERROR = 1,
    EXIT_COMMUNICATION_ERROR = 2,
    EXIT_REQUEST_REJECTED = 3,
    EXIT_SAFETY_OVERRIDE = 4,
    EXIT_RESPONSE_TIMEOUT = 5
};

/* Display supported commands */
static void print_usage(const char *program)
{
    fprintf(stderr,
            "Usage:\n"
            "  %s lighting <0-100|auto>\n"
            "  %s fan <on|off|auto>\n"
            "\n"
            "Brightness must be a multiple of 10.\n",
            program,
            program);
}

/* Convert a brightness argument to a numeric value */
static int parse_brightness(const char *text,
                            uint8_t *value)
{
    char *end;
    long number;

    if (text == NULL ||
        value == NULL ||
        text[0] == '\0')
    {
        return -1;
    }

    /* Accept decimal digits only */
    if (strspn(text, "0123456789") != strlen(text))
        return -1;

    errno = 0;

    number = strtol(text, &end, 10);

    if (errno != 0 ||
        *end != '\0' ||
        number < 0 ||
        number > 100 ||
        number % 10 != 0)
    {
        return -1;
    }

    *value = (uint8_t)number;

    return 0;
}

/* Convert command line arguments into a control request */
static int parse_command(int argc,
                         char *argv[],
                         ControlRequest *request,
                         const char **path)
{
    if (argc != 3 ||
        request == NULL ||
        path == NULL)
    {
        return -1;
    }

    memset(request, 0, sizeof(*request));

    request->version = CONTROL_VERSION;

    /* Lighting commands */
    if (strcmp(argv[1], "lighting") == 0)
    {
        *path = LIGHTING_CONTROL_PATH;

        if (strcmp(argv[2], "auto") == 0)
        {
            request->command = CONTROL_SET_AUTO;
        }
        else
        {
            request->command = CONTROL_SET_BRIGHTNESS;

            if (parse_brightness(argv[2],
                                 &request->value) != 0)
            {
                return -1;
            }
        }
    }

    /* Fan commands */
    else if (strcmp(argv[1], "fan") == 0)
    {
        *path = TEMPERATURE_CONTROL_PATH;

        if (strcmp(argv[2], "auto") == 0)
        {
            request->command = CONTROL_SET_AUTO;
        }
        else if (strcmp(argv[2], "on") == 0)
        {
            request->command = CONTROL_SET_FAN;
            request->value = 1;
        }
        else if (strcmp(argv[2], "off") == 0)
        {
            request->command = CONTROL_SET_FAN;
            request->value = 0;
        }
        else
        {
            return -1;
        }
    }
    else
    {
        return -1;
    }

    return control_validate_request(request) == CONTROL_OK
           ? 0 : -1;
}
/* Send one request and wait for the server response */
static int execute_request(
    const char *path,
    const ControlRequest *request,
    ControlResponse *response)
{
    struct sockaddr_un local = {0};
    struct sockaddr_un remote = {0};

    struct pollfd pfd = {0};

    int fd;
    int result;
    int saved_errno;

    int64_t deadline;
    int64_t now;
    int64_t remaining;

    ssize_t bytes;

    if (path == NULL ||
        request == NULL ||
        response == NULL)
    {
        errno = EINVAL;
        return -1;
    }

    if (strlen(path) >= sizeof(remote.sun_path))
    {
        errno = ENAMETOOLONG;
        return -1;
    }

    /* Create a non-blocking client socket */
    fd = socket(AF_UNIX,
                SOCK_DGRAM |
                SOCK_NONBLOCK |
                SOCK_CLOEXEC,
                0);

    if (fd < 0)
        return -1;

    /* Ask Linux to assign a temporary abstract address */
    local.sun_family = AF_UNIX;

    if (bind(fd,
             (struct sockaddr *)&local,
             sizeof(sa_family_t)) != 0)
    {
        goto fail;
    }

    /* Configure the destination address */
    remote.sun_family = AF_UNIX;

    memcpy(remote.sun_path,
           path,
           strlen(path) + 1);

    /* Restrict communication to the selected server */
    if (connect(fd,
                (struct sockaddr *)&remote,
                sizeof(remote)) != 0)
    {
        goto fail;
    }

    /* Send the complete request */
    bytes = send(fd,
                 request,
                 sizeof(*request),
                 0);

    if (bytes < 0)
        goto fail;

    if (bytes != (ssize_t)sizeof(*request))
    {
        errno = EIO;
        goto fail;
    }

    /* Calculate the response deadline */
    now = timing_now_ms();

    if (now < 0)
        goto fail;

    deadline = now + CONTROL_TIMEOUT_MS;

    pfd.fd = fd;
    pfd.events = POLLIN;

    /* Wait for a response */
    while (1)
    {
        now = timing_now_ms();

        if (now < 0)
            goto fail;

        remaining = deadline - now;

        if (remaining <= 0)
        {
            errno = ETIMEDOUT;
            goto fail;
        }

        result = poll(&pfd, 1, (int)remaining);

        if (result < 0)
        {
            if (errno == EINTR)
                continue;

            goto fail;
        }

        if (result == 0)
        {
            errno = ETIMEDOUT;
            goto fail;
        }

        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
        {
            errno = EIO;
            goto fail;
        }

        if (pfd.revents & POLLIN)
            break;
    }

    /* Receive the response */
    bytes = recv(fd,
                 response,
                 sizeof(*response),
                 MSG_TRUNC);

    if (bytes < 0)
        goto fail;

    /* Validate response structure */
    if (bytes != (ssize_t)sizeof(*response) ||
        response->version != CONTROL_VERSION ||
        response->result > CONTROL_INVALID_VERSION ||
        response->mode > CONTROL_MODE_MANUAL)
    {
        errno = EBADMSG;
        goto fail;
    }

    close(fd);

    return 0;

fail:
    saved_errno = errno;

    close(fd);

    errno = saved_errno;

    return -1;
}
/* Convert server result codes to readable messages */
static const char *result_message(uint8_t result)
{
    switch (result)
    {
        case CONTROL_OK:
            return "Command completed successfully";

        case CONTROL_INVALID_COMMAND:
            return "Invalid command";

        case CONTROL_INVALID_VALUE:
            return "Invalid value";

        case CONTROL_HARDWARE_ERROR:
            return "Hardware operation failed";

        case CONTROL_SAFETY_OVERRIDE:
            return "Safety override active";

        case CONTROL_INVALID_VERSION:
            return "Unsupported protocol version";

        default:
            return "Unknown response";
    }
}

int main(int argc, char *argv[])
{
    ControlRequest request;
    ControlResponse response;

    const char *path = NULL;

    /* Parse user command */
    if (parse_command(argc,
                      argv,
                      &request,
                      &path) != 0)
    {
        print_usage(argv[0]);

        return EXIT_USAGE_ERROR;
    }

    /* Communicate with the selected controller */
    if (execute_request(path,
                        &request,
                        &response) != 0)
    {
        if (errno == ETIMEDOUT)
        {
            fprintf(stderr,
                    "Response timeout. "
                    "Check current system status.\n");

            return EXIT_RESPONSE_TIMEOUT;
        }

        fprintf(stderr,
                "Communication error: %s\n",
                strerror(errno));

        return EXIT_COMMUNICATION_ERROR;
    }

    /* Handle rejected commands */
    if (response.result != CONTROL_OK)
    {
        fprintf(stderr,
                "%s\n",
                result_message(response.result));

        if (response.result == CONTROL_SAFETY_OVERRIDE)
            return EXIT_SAFETY_OVERRIDE;

        return EXIT_REQUEST_REJECTED;
    }

    /* Validate the returned output value */
    if (strcmp(argv[1], "lighting") == 0)
    {
        if (response.value > 100 ||
            response.value % 10 != 0)
        {
            fprintf(stderr, "Invalid lighting response\n");
            return EXIT_COMMUNICATION_ERROR;
        }
    }
    else if (response.value > 1)
    {
        fprintf(stderr, "Invalid fan response\n");
        return EXIT_COMMUNICATION_ERROR;
    }

    /* Report the applied operating mode and value */
    printf("mode=%s\n",
           response.mode == CONTROL_MODE_AUTO
           ? "AUTO" : "MANUAL");

    printf("value=%u\n",
           (unsigned int)response.value);

    return EXIT_CONTROL_OK;
}
