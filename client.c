
#include "common.h"
#include <pthread.h>
#include <sys/time.h>

int sock = -1;
pthread_t recv_thread;

/* 서버 메시지 수신 쓰레드 */
void *receive_message(void *arg)
{
    int client_sock = *(int *)arg;
    Packet packet;

    while (recv_packet(client_sock, &packet) == 0) {
        char *data = calloc((size_t)packet.size + 1, 1);

        if (data == NULL)
            break;

        if (packet.size > 0 &&
            recv_all(client_sock, data, packet.size) < 0) {

            free(data);
            break;
        }

        switch (packet.type) {
            case MESSAGE: {
                char msg[BUF_SIZE + 300];

                snprintf(msg, sizeof(msg),
                         "%s: %s", packet.name, data);

                display_message(MESSAGE, msg);

                break;
            }

            case FILE_DATA:
                save_file(packet.name, data, packet.size);
                break;

            case ROOM_STATE:
                display_message(ROOM_STATE, packet.name);
                break;

            case NOTICE:
            case ROOMS:
            case USERS:
                display_message(packet.type, data);
                break;
        }

        free(data);
    }

    display_message(-1, "서버와의 연결이 종료되었습니다.");

    return NULL;
}

/* TCP 서버 연결 */
int connect_server(const char *ip)
{
    struct sockaddr_in server_addr;
    struct timeval timeout = {5, 0};

    if (sock != -1)
        return -1;

    sock = socket(AF_INET, SOCK_STREAM, 0);

    if (sock < 0)
        return -1;

    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);

    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO,
               &timeout, sizeof(timeout));

    if (inet_pton(AF_INET, ip,
                  &server_addr.sin_addr) != 1 ||
        connect(sock, (struct sockaddr *)&server_addr,
                sizeof(server_addr)) < 0) {

        close(sock);
        sock = -1;

        return -1;
    }

    if (pthread_create(&recv_thread, NULL,
                       receive_message, &sock) != 0) {

        close(sock);
        sock = -1;

        return -1;
    }

    return 0;
}

/* 서버에 요청 전송 */
int send_request(int type, const char *name,
                 const void *data, uint32_t size)
{
    if (sock == -1) {
        display_message(NOTICE,
                        "서버에 먼저 연결하세요.");
        return -1;
    }

    if (send_packet(sock, type, name, data, size) < 0) {
        display_message(NOTICE, "데이터 전송 실패");
        shutdown(sock, SHUT_RDWR);
        return -1;
    }

    return 0;
}

void disconnect_server(void)
{
    if (sock != -1) {
        shutdown(sock, SHUT_RDWR);

        pthread_join(recv_thread, NULL);

        close(sock);
        sock = -1;
    }
}

int main(int argc, char *argv[])
{
    run_gui(argc, argv);

    disconnect_server();

    return 0;
}
