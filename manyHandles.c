#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <poll.h>

#include "networks.h"
#include "pdu.h"

#define MAXBUF 1024
#define DEFAULT_COUNT 300
#define DEBUG_FLAG 0

static int register_handle(int fd, const char *handle) {
    uint8_t buf[MAXBUF];
    uint8_t reply[MAXBUF];
    size_t len = strlen(handle);
    int rlen;

    if (len == 0 || len > 100) return -1;

    buf[0] = 1;
    buf[1] = (uint8_t)len;
    memcpy(buf + 2, handle, len);

    if (sendPDU(fd, buf, (int)(2 + len)) < 0) return -2;

    rlen = recvPDU(fd, reply, MAXBUF);
    if (rlen <= 0) return -3;

    if (reply[0] == 2) return 0;
    if (reply[0] == 3) return 1;

    return -4;
}

int main(int argc, char *argv[]) {
    char *serverName;
    char *serverPort;
    int num_clients;
    int *fds;
    int connected;
    int registered;
    int i;

    if (argc < 3 || argc > 4) return 1;

    serverName = argv[1];
    serverPort = argv[2];
    num_clients = (argc == 4) ? atoi(argv[3]) : DEFAULT_COUNT;
    if (num_clients <= 0) return 1;

    fds = (int *)calloc((size_t)num_clients, sizeof(int));
    if (!fds) return 1;

    connected = 0;
    registered = 0;

    for (i = 0; i < num_clients; i++) {
        int fd = tcpClientSetup(serverName, serverPort, DEBUG_FLAG);
        char handle[128];
        int rc;

        if (fd < 0) {
            printf("connect failed at i=%d\n", i);
            break;
        }

        fds[connected++] = fd;

        sprintf(handle, "test%d", i);

        rc = register_handle(fd, handle);
        if (rc == 0) {
            registered++;
        } else {
            printf("register failed at i=%d rc=%d\n", i, rc);
            break;
        }

        if ((i + 1) % 25 == 0) {
            printf("connected=%d registered=%d\n", connected, registered);
            fflush(stdout);
        }
    }

    printf("final: connected=%d registered=%d\n", connected, registered);

    {
        struct pollfd pfd;
        pfd.fd = STDIN_FILENO;
        pfd.events = POLLIN;
        poll(&pfd, 1, -1);
    }

    for (i = 0; i < connected; i++) close(fds[i]);
    free(fds);
    return 0;
}
