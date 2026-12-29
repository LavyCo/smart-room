#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/epoll.h>

#include "control.h"

#define SERVER_PATH "./test.control"
#define CLIENT_PATH "./test.client"

/* Create a local test client */
static int create_client(void)
{
    struct sockaddr_un addr = {0};

    int fd = socket(AF_UNIX,
                    SOCK_DGRAM |
                    SOCK_NONBLOCK |
                    SOCK_CLOEXEC,
                    0);

    assert(fd >= 0);

    addr.sun_family = AF_UNIX;

    strcpy(addr.sun_path, CLIENT_PATH);

    assert(bind(fd,
                (struct sockaddr *)&addr,
                sizeof(addr)) == 0);

    return fd;
}

/* Send a test datagram to the server */
static void send_request(int fd,
                         const void *data,
                         size_t size)
{
    struct sockaddr_un addr = {0};

    addr.sun_family = AF_UNIX;

    strcpy(addr.sun_path, SERVER_PATH);

    ssize_t sent = sendto(fd,
                          data,
                          size,
                          0,
                          (struct sockaddr *)&addr,
                          sizeof(addr));

    assert(sent == (ssize_t)size);
}

int main(void)
{
    ControlServer server;
    ControlPeer peer;

    ControlRequest request =
    {
        .version = CONTROL_VERSION,
        .command = CONTROL_SET_BRIGHTNESS,
        .value = 50,
        .reserved = 0
    };

    ControlRequest received;

    ControlResponse response =
    {
        .version = CONTROL_VERSION,
        .result = CONTROL_OK,
        .mode = CONTROL_MODE_MANUAL,
        .value = 50
    };

    ControlResponse reply;

    struct epoll_event event = {0};
    struct epoll_event ready = {0};

    int client_fd;
    int epoll_fd;
    int result;

    /* TEST 1 - Server initialization */
    assert(control_server_init(&server,
                               SERVER_PATH) == 0);

    puts("[PASS] 1 Server initialization");

    /* TEST 2 - Client initialization */
    client_fd = create_client();

    puts("[PASS] 2 Client initialization");

    /* TEST 3 - Register server with epoll */
    epoll_fd = epoll_create1(EPOLL_CLOEXEC);

    assert(epoll_fd >= 0);

    event.events = EPOLLIN;
    event.data.fd = server.socket_fd;

    assert(epoll_ctl(epoll_fd,
                     EPOLL_CTL_ADD,
                     server.socket_fd,
                     &event) == 0);

    puts("[PASS] 3 Epoll registration");

    /* TEST 4 - No pending message */
    result = control_server_receive(&server,
                                    &received,
                                    &peer);

    assert(result == 0);

    puts("[PASS] 4 Empty non-blocking receive");

    /* TEST 5 - Send a valid request */
    send_request(client_fd,
                 &request,
                 sizeof(request));

    puts("[PASS] 5 Request sent");

    /* TEST 6 - Verify epoll notification */
    result = epoll_wait(epoll_fd,
                        &ready,
                        1,
                        1000);

    assert(result == 1);

    assert(ready.data.fd == server.socket_fd);

    assert(ready.events & EPOLLIN);

    puts("[PASS] 6 EPOLLIN received");

    /* TEST 7 - Receive and validate request */
    result = control_server_receive(&server,
                                    &received,
                                    &peer);

    assert(result == 1);

    assert(received.version == CONTROL_VERSION);

    assert(received.command ==
           CONTROL_SET_BRIGHTNESS);

    assert(received.value == 50);

    assert(received.reserved == 0);

    assert(control_validate_request(&received)
           == CONTROL_OK);

    puts("[PASS] 7 Request received and validated");

    /* TEST 8 - Verify sender identity */
    assert(peer.address.sun_family == AF_UNIX);

    assert(strcmp(peer.address.sun_path,
                  CLIENT_PATH) == 0);

    puts("[PASS] 8 Client address verified");

    /* TEST 9 - Send response */
    assert(control_server_reply(&server,
                                &peer,
                                &response) == 0);

    puts("[PASS] 9 Response sent");

    /* TEST 10 - Read response at client */
    ssize_t bytes = recv(client_fd,
                         &reply,
                         sizeof(reply),
                         MSG_TRUNC);

    assert(bytes == (ssize_t)sizeof(reply));

    assert(reply.version == CONTROL_VERSION);
    assert(reply.result == CONTROL_OK);
    assert(reply.mode == CONTROL_MODE_MANUAL);
    assert(reply.value == 50);

    puts("[PASS] 10 Response received");

    /* TEST 11 - Reject short message */
    unsigned char short_msg[2] = {1, 2};

    send_request(client_fd,
                 short_msg,
                 sizeof(short_msg));

    result = control_server_receive(&server,
                                    &received,
                                    &peer);

    assert(result == -1);
    assert(errno == EBADMSG);

    puts("[PASS] 11 Short message rejected");

    /* TEST 12 - Reject oversized message */
    unsigned char large_msg[16] = {0};

    send_request(client_fd,
                 large_msg,
                 sizeof(large_msg));

    result = control_server_receive(&server,
                                    &received,
                                    &peer);

    assert(result == -1);
    assert(errno == EBADMSG);

    puts("[PASS] 12 Oversized message rejected");

    /* TEST 13 - Reject empty message */
    send_request(client_fd,
                 &request,
                 0);

    result = control_server_receive(&server,
                                    &received,
                                    &peer);

    assert(result == -1);
    assert(errno == EBADMSG);

    puts("[PASS] 13 Empty message rejected");

    /* TEST 14 - Client without return address */
    int anonymous_fd = socket(AF_UNIX,
                              SOCK_DGRAM |
                              SOCK_NONBLOCK |
                              SOCK_CLOEXEC,
                              0);

    assert(anonymous_fd >= 0);

    send_request(anonymous_fd,
                 &request,
                 sizeof(request));

    result = control_server_receive(&server,
                                    &received,
                                    &peer);

    assert(result == -1);
    assert(errno == EBADMSG);

    close(anonymous_fd);

    puts("[PASS] 14 Anonymous client rejected");

    /* TEST 15 - Client disappears before reply */
    send_request(client_fd,
                 &request,
                 sizeof(request));

    assert(control_server_receive(&server,
                                  &received,
                                  &peer) == 1);

    close(client_fd);

    assert(unlink(CLIENT_PATH) == 0);

    result = control_server_reply(&server,
                                  &peer,
                                  &response);

    assert(result == -1);

    assert(errno == ENOENT ||
           errno == ECONNREFUSED);

    puts("[PASS] 15 Disconnected client handled");

    /* TEST 16 - Recovery after client failure */
    client_fd = create_client();

    request.command = CONTROL_SET_AUTO;
    request.value = 0;

    send_request(client_fd,
                 &request,
                 sizeof(request));

    assert(control_server_receive(&server,
                                  &received,
                                  &peer) == 1);

    assert(control_validate_request(&received)
           == CONTROL_OK);

    response.mode = CONTROL_MODE_AUTO;
    response.value = 0;

    assert(control_server_reply(&server,
                                &peer,
                                &response) == 0);

    bytes = recv(client_fd,
                 &reply,
                 sizeof(reply),
                 MSG_TRUNC);

    assert(bytes == (ssize_t)sizeof(reply));

    assert(reply.result == CONTROL_OK);
    assert(reply.mode == CONTROL_MODE_AUTO);
    assert(reply.value == 0);

    puts("[PASS] 16 Communication recovered");

    /* TEST 17 - Resource cleanup */
    close(client_fd);

    close(epoll_fd);

    assert(unlink(CLIENT_PATH) == 0);

    control_server_close(&server);

    assert(access(SERVER_PATH, F_OK) == -1);
    assert(errno == ENOENT);

    puts("[PASS] 17 Resource cleanup");

    puts("");
    puts("================================");
    puts("All 17 communication tests passed");
    puts("================================");

    return EXIT_SUCCESS;
}
