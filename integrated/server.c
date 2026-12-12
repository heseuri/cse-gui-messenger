#include "common.h"
#include <sys/select.h>
#include <sys/time.h>

typedef struct {
    int sock;
    char name[NAME_SIZE];
    int room;
} Client;

Client clients[MAX_CLIENT];

char rooms[MAX_ROOM][NAME_SIZE];

int room_count = 1;

/* 안내 메시지 전송 */
void notice(int sock, const char *msg)
{
    send_packet(sock, NOTICE, "", msg, strlen(msg));
}

/* 같은 채팅방 사용자에게 데이터 전달 */
void broadcast(int room, int type, const char *name,
               const void *data, int size, int except)
{
    for (int i = 0; i < MAX_CLIENT; i++) {
        if (clients[i].sock != -1 &&
            clients[i].room == room &&
            i != except) {

            if (send_packet(clients[i].sock, type,
                            name, data, size) < 0) {

                shutdown(clients[i].sock, SHUT_RDWR);
            }
        }
    }
}

/* 채팅방 검색 */
int find_room(const char *name)
{
    for (int i = 0; i < room_count; i++) {
        if (strcmp(rooms[i], name) == 0)
            return i;
    }

    return -1;
}

/* 이름 확인 */
int valid_name(const char *name)
{
    return strlen(name) > 0 &&
           strlen(name) < NAME_SIZE &&
           strchr(name, '\n') == NULL &&
           strchr(name, '\r') == NULL;
}

/* 채팅방 및 사용자 목록 갱신 */
void update_lists(void)
{
    char room_list[BUF_SIZE] = "";

    for (int i = 0; i < room_count; i++) {
        strcat(room_list, rooms[i]);
        strcat(room_list, "\n");
    }

    for (int i = 0; i < MAX_CLIENT; i++) {
        if (clients[i].sock == -1 ||
            clients[i].name[0] == '\0')
            continue;

        char user_list[BUF_SIZE] = "";

        send_packet(clients[i].sock, ROOMS,
                    "", room_list, strlen(room_list));

        if (clients[i].room >= 0) {
            for (int j = 0; j < MAX_CLIENT; j++) {
                if (clients[j].sock != -1 &&
                    clients[j].room == clients[i].room) {

                    strcat(user_list, clients[j].name);
                    strcat(user_list, "\n");
                }
            }
        }

        send_packet(clients[i].sock, USERS,
                    "", user_list, strlen(user_list));

        const char *room_name = clients[i].room >= 0 ? rooms[clients[i].room] : "";
        send_packet(clients[i].sock, ROOM_STATE, room_name, NULL, 0);
    }
}

/* 채팅방 퇴장 */
void leave_room(int index)
{
    char msg[BUF_SIZE];

    int room = clients[index].room;

    if (room < 0)
        return;

    snprintf(msg, sizeof(msg),
             "%s님이 퇴장했습니다.",
             clients[index].name);

    clients[index].room = -1;

    broadcast(room, NOTICE, "",
              msg, strlen(msg), -1);
}

/* 채팅방 입장 */
void enter_room(int index, int room)
{
    char msg[BUF_SIZE];

    if (clients[index].room == room) {
        notice(clients[index].sock,
               "이미 해당 채팅방에 있습니다.");
        return;
    }

    leave_room(index);

    clients[index].room = room;

    snprintf(msg, sizeof(msg),
             "%s님이 %s에 입장했습니다.",
             clients[index].name, rooms[room]);

    broadcast(room, NOTICE, "",
              msg, strlen(msg), -1);

    update_lists();

    printf("%s -> %s\n",
           clients[index].name, rooms[room]);
}

/* 사용자 등록 */
void register_user(int index, const char *name)
{
    int sock = clients[index].sock;

    if (clients[index].name[0] != '\0') {
        notice(sock, "이미 등록된 사용자입니다.");
        return;
    }

    if (!valid_name(name)) {
        notice(sock, "잘못된 사용자 이름입니다.");
        return;
    }

    for (int i = 0; i < MAX_CLIENT; i++) {
        if (clients[i].sock != -1 &&
            strcmp(clients[i].name, name) == 0) {

            notice(sock, "이미 사용 중인 이름입니다.");
            return;
        }
    }

    strcpy(clients[index].name, name);

    notice(sock, "사용자 등록 완료");

    enter_room(index, 0);
}

/* 채팅방 생성 */
void create_room(int index, const char *name)
{
    int sock = clients[index].sock;

    if (!valid_name(name)) {
        notice(sock, "잘못된 채팅방 이름입니다.");
        return;
    }

    if (find_room(name) != -1) {
        notice(sock, "이미 존재하는 채팅방입니다.");
        return;
    }

    if (room_count >= MAX_ROOM) {
        notice(sock, "채팅방 생성 한도 초과");
        return;
    }

    strcpy(rooms[room_count], name);

    room_count++;

    notice(sock, "채팅방 생성 완료");

    enter_room(index, room_count - 1);
}

/* 클라이언트 연결 종료 */
void disconnect_client(int index)
{
    printf("접속 종료: %s\n", clients[index].name);

    leave_room(index);

    close(clients[index].sock);

    clients[index].sock = -1;
    clients[index].room = -1;
    clients[index].name[0] = '\0';

    update_lists();
}

/* 클라이언트 요청 처리 */
void handle_client(int index)
{
    Packet packet;

    char msg[BUF_SIZE];

    int room;
    int sock = clients[index].sock;

    if (recv_packet(sock, &packet) < 0) {
        disconnect_client(index);
        return;
    }

    char *data = calloc((size_t)packet.size + 1, 1);

    if (data == NULL) {
        disconnect_client(index);
        return;
    }

    if (packet.size > 0 &&
        recv_all(sock, data, packet.size) < 0) {

        free(data);
        disconnect_client(index);

        return;
    }

    if (packet.type != REGISTER &&
        clients[index].name[0] == '\0') {

        notice(sock, "사용자 등록이 필요합니다.");

        free(data);

        return;
    }

    switch (packet.type) {

        case REGISTER:
            register_user(index, data);
            break;

        case CREATE:
            create_room(index, data);
            break;

        case JOIN:
            room = find_room(data);

            if (room == -1)
                notice(sock, "존재하지 않는 채팅방입니다.");
            else
                enter_room(index, room);

            break;

        case LEAVE:
            leave_room(index);

            notice(sock, "채팅방에서 나왔습니다.");

            update_lists();

            break;

        case MESSAGE:
            room = clients[index].room;

            if (room < 0) {
                notice(sock, "채팅방에 입장하세요.");
                break;
            }

            if (packet.size == 0 ||
                packet.size >= BUF_SIZE) {

                notice(sock, "메시지 길이를 확인하세요.");
                break;
            }

            broadcast(room, MESSAGE,
                      clients[index].name,
                      data, packet.size, -1);

            printf("[%s] %s: %s\n",
                   rooms[room], clients[index].name, data);

            break;

        case FILE_DATA:
            room = clients[index].room;

            if (room < 0) {
                notice(sock, "채팅방에 입장하세요.");
                break;
            }

            if (packet.name[0] == '\0') {
                notice(sock, "잘못된 파일 이름입니다.");
                break;
            }

            broadcast(room, FILE_DATA,
                      packet.name,
                      data, packet.size, index);

            snprintf(msg, sizeof(msg),
                     "%s님이 파일을 전송했습니다: %s",
                     clients[index].name, packet.name);

            broadcast(room, NOTICE, "",
                      msg, strlen(msg), -1);

            printf("[FILE] %s: %s (%u bytes)\n",
                   clients[index].name,
                   packet.name, packet.size);

            break;

        case ROOMS:
        case USERS:
            update_lists();
            break;

        default:
            notice(sock, "잘못된 요청입니다.");
    }

    free(data);
}

int main(int argc, char *argv[])
{
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--local") != 0)) {
        fprintf(stderr, "Usage: %s [--local]\n", argv[0]);
        return 1;
    }

    int server_sock, client_sock;
    int maxfd;
    int option = 1;

    struct sockaddr_in server_addr, client_addr;

    socklen_t addr_size;

    fd_set readfds;

    strcpy(rooms[0], "Lobby");

    for (int i = 0; i < MAX_CLIENT; i++) {
        clients[i].sock = -1;
        clients[i].room = -1;
    }

    /* TCP 소켓 생성 */
    server_sock = socket(AF_INET, SOCK_STREAM, 0);

    if (server_sock < 0) {
        perror("socket");
        return 1;
    }

    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR,
               &option, sizeof(option));

    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(argc == 2 ? INADDR_LOOPBACK : INADDR_ANY);
    server_addr.sin_port = htons(PORT);

    /* 서버 주소 설정 */
    if (bind(server_sock,
             (struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0) {

        perror("bind");
        close(server_sock);

        return 1;
    }

    /* 연결 요청 대기 */
    if (listen(server_sock, 5) < 0) {
        perror("listen");
        close(server_sock);

        return 1;
    }

    if (server_sock >= FD_SETSIZE) {
        close(server_sock);
        return 1;
    }

    printf("============================\n");
    printf(" Linux Messenger Server\n");
    printf(" Port: %d\n", PORT);
    printf("============================\n");

    /* select를 이용한 다중 접속 처리 */
    while (1) {
        FD_ZERO(&readfds);
        FD_SET(server_sock, &readfds);

        maxfd = server_sock;

        for (int i = 0; i < MAX_CLIENT; i++) {
            if (clients[i].sock != -1) {
                FD_SET(clients[i].sock, &readfds);

                if (clients[i].sock > maxfd)
                    maxfd = clients[i].sock;
            }
        }

        if (select(maxfd + 1, &readfds,
                   NULL, NULL, NULL) < 0) {

            if (errno == EINTR)
                continue;

            perror("select");

            break;
        }

        /* 새로운 클라이언트 연결 */
        if (FD_ISSET(server_sock, &readfds)) {
            addr_size = sizeof(client_addr);

            client_sock = accept(
                server_sock,
                (struct sockaddr *)&client_addr,
                &addr_size);

            if (client_sock >= 0) {
                int i;

                struct timeval timeout = {5, 0};

                setsockopt(client_sock, SOL_SOCKET,
                           SO_RCVTIMEO,
                           &timeout, sizeof(timeout));

                setsockopt(client_sock, SOL_SOCKET,
                           SO_SNDTIMEO,
                           &timeout, sizeof(timeout));

                for (i = 0; i < MAX_CLIENT; i++) {
                    if (clients[i].sock == -1)
                        break;
                }

                if (i == MAX_CLIENT ||
                    client_sock >= FD_SETSIZE) {

                    notice(client_sock, "서버 인원 초과");

                    close(client_sock);

                } else {
                    clients[i].sock = client_sock;
                    clients[i].room = -1;
                    clients[i].name[0] = '\0';

                    printf("클라이언트 접속: %s\n",
                           inet_ntoa(client_addr.sin_addr));

                    notice(client_sock,
                           "서버에 연결되었습니다.");
                }
            }
        }

        /* 기존 클라이언트 요청 처리 */
        for (int i = 0; i < MAX_CLIENT; i++) {
            if (clients[i].sock != -1 &&
                FD_ISSET(clients[i].sock, &readfds)) {

                handle_client(i);
            }
        }
    }

    for (int i = 0; i < MAX_CLIENT; i++) {
        if (clients[i].sock != -1)
            close(clients[i].sock);
    }

    close(server_sock);

    return 0;
}
