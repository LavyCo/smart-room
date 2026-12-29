#ifndef CONTROL_H
#define CONTROL_H

#include <stdint.h>
#include <sys/socket.h>
#include <sys/un.h>

/* Local control socket paths */
#define LIGHTING_CONTROL_PATH \
    "/run/smart-room/lighting.control"

#define TEMPERATURE_CONTROL_PATH \
    "/run/smart-room/temperature.control"

/* Control protocol settings */
#define CONTROL_VERSION 1
#define CONTROL_TIMEOUT_MS 2000

/* Operating modes */
typedef enum
{
    CONTROL_MODE_AUTO = 0,
    CONTROL_MODE_MANUAL = 1
} ControlMode;

/* Supported commands */
typedef enum
{
    CONTROL_SET_AUTO = 1,
    CONTROL_SET_BRIGHTNESS = 2,
    CONTROL_SET_FAN = 3
} ControlCommand;

/* Command execution results */
typedef enum
{
    CONTROL_OK = 0,
    CONTROL_INVALID_COMMAND = 1,
    CONTROL_INVALID_VALUE = 2,
    CONTROL_HARDWARE_ERROR = 3,
    CONTROL_SAFETY_OVERRIDE = 4,
    CONTROL_INVALID_VERSION = 5
} ControlResult;

/* Control request message */
typedef struct
{
    uint8_t version;
    uint8_t command;
    uint8_t value;
    uint8_t reserved;
} ControlRequest;

/* Control response message */
typedef struct
{
    uint8_t version;
    uint8_t result;
    uint8_t mode;
    uint8_t value;
} ControlResponse;

/* Control server resources */
typedef struct
{
    int socket_fd;
    int lock_fd;

    char path[sizeof(((struct sockaddr_un *)0)->sun_path)];

} ControlServer;

/* Address of the requesting client */
typedef struct
{
    struct sockaddr_un address;

    socklen_t address_length;

} ControlPeer;

/* Initialize a local control server */
int control_server_init(ControlServer *server,
                        const char *path);

/* Release control server resources */
void control_server_close(ControlServer *server);

/*
 * Receive a control request.
 *
 * Returns:
 *  1 - Request received
 *  0 - No request available
 * -1 - Receive error or malformed message
 */
int control_server_receive(ControlServer *server,
                           ControlRequest *request,
                           ControlPeer *peer);

/* Validate a control protocol request */
ControlResult control_validate_request(
    const ControlRequest *request);

/* Send the execution result to the requesting client */
int control_server_reply(ControlServer *server,
                         const ControlPeer *peer,
                         const ControlResponse *response);

#endif