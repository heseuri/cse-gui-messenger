
#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>
#include <errno.h>
#include <sys/socket.h>
#include <arpa/inet.h>

#define PORT 3490
#define BUF_SIZE 1024
#define MAX_CLIENT 30
#define MAX_ROOM 10
#define NAME_SIZE 32
#define MAX_FILE (10 * 1024 * 1024)

#define REGISTER 1
#define CREATE 2
#define JOIN 3
#define MESSAGE 4
#define FILE_DATA 5
#define NOTICE 6
#define ROOMS 7
#define USERS 8
#define LEAVE 9
#define ROOM_STATE 10

typedef struct {
    uint32_t type;
    uint32_t size;
    char name[256];
} Packet;

static inline int send_all(int sock, const void *data, size_t size)
{
    const char *p = data;

    while (size > 0) {
        ssize_t n = send(sock, p, size, MSG_NOSIGNAL);

        if (n < 0 && errno == EINTR)
            continue;

        if (n <= 0)
            return -1;

        p += n;
        size -= n;
    }

    return 0;
}

static inline int recv_all(int sock, void *data, size_t size)
{
    char *p = data;

    while (size > 0) {
        ssize_t n = recv(sock, p, size, 0);

        if (n < 0 && errno == EINTR)
            continue;

        if (n <= 0)
            return -1;

        p += n;
        size -= n;
    }

    return 0;
}

static inline int send_packet(int sock, int type,
                              const char *name,
                              const void *data, uint32_t size)
{
    Packet packet = {0};

    packet.type = htonl(type);
    packet.size = htonl(size);

    if (name != NULL)
        snprintf(packet.name, sizeof(packet.name), "%s", name);

    if (send_all(sock, &packet, sizeof(packet)) < 0)
        return -1;

    if (size > 0)
        return send_all(sock, data, size);

    return 0;
}

static inline int recv_packet(int sock, Packet *packet)
{
    if (recv_all(sock, packet, sizeof(Packet)) < 0)
        return -1;

    packet->type = ntohl(packet->type);
    packet->size = ntohl(packet->size);
    packet->name[255] = '\0';

    if (packet->size > MAX_FILE)
        return -1;

    return 0;
}

/* client.c */
int connect_server(const char *ip);
int send_request(int type, const char *name,
                 const void *data, uint32_t size);
void disconnect_server(void);

/* gui.c */
void display_message(int type, const char *text);
void display_received_file(const char *name, const char *path, int size);
void run_gui(int argc, char *argv[]);

/* file_transfer.c */
int transfer_file(const char *path);
void save_file(const char *name, const char *data, int size);

#endif
