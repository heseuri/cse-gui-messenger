#include "common.h"
#include "messenger_view.h"
#include <pthread.h>
#include <sys/stat.h>
#include <sys/time.h>

GtkWidget *window;
GtkWidget *ip_entry;
GtkWidget *name_entry;
GtkWidget *room_entry;
GtkWidget *msg_entry;

GtkWidget *chat_view;
GtkWidget *room_view;
GtkWidget *user_view;
GtkWidget *status_label;
static MessengerView view;

int sock = -1;

pthread_t recv_thread;

typedef struct {
    int type;
    char *text;
} DisplayData;

void disconnect_server(void);

int send_request(int type, const char *name,
                 const void *data, uint32_t size);

/* =====================================
   GUI 메시지 출력
   ===================================== */

void set_text(GtkWidget *view, const char *text)
{
    GtkTextBuffer *buffer;

    buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));

    gtk_text_buffer_set_text(buffer, text, -1);
}

void append_chat(const char *text)
{
    view_chat_append(&view, text, "notice");
}

/* GTK 메인 스레드에서 화면 갱신 */
gboolean update_display(gpointer arg)
{
    DisplayData *data = arg;

    if (data->type == ROOMS) {
        set_text(room_view, data->text);

    } else if (data->type == USERS) {
        set_text(user_view, data->text);
        view_count(&view, data->text);

    } else if (data->type == ROOM_STATE) {
        view_room(&view, data->text);

    } else if (data->type == VIEW_DISCONNECTED) {
        append_chat(data->text);

        disconnect_server();

        set_text(room_view, "");
        set_text(user_view, "");

        view_room(&view, "");
        view_count(&view, "");
        view_connection(&view, "서버 연결 종료", FALSE);

    } else if (data->type == VIEW_FILE_RECEIVED) {
        view_chat_append(&view, data->text, "file-title");

    } else if (data->type == MESSAGE) {
        view_chat_append(&view, data->text, "message");

    } else {
        append_chat(data->text);
    }

    g_free(data->text);
    g_free(data);

    return G_SOURCE_REMOVE;
}

void display_message(int type, const char *text)
{
    DisplayData *data = g_malloc(sizeof(DisplayData));

    data->type = type;
    data->text = g_utf8_make_valid(text, -1);

    g_idle_add(update_display, data);
}

/* =====================================
   파일 전송 및 수신 기능
   ===================================== */

/* 파일 읽기 및 전송 */
int transfer_file(const char *path)
{
    FILE *fp;

    char *buffer;
    const char *name;

    char msg[BUF_SIZE];

    long size;

    fp = fopen(path, "rb");

    if (fp == NULL) {
        display_message(NOTICE, "파일 열기 실패");
        return -1;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);

        display_message(NOTICE, "파일 크기 확인 실패");

        return -1;
    }

    size = ftell(fp);

    rewind(fp);

    if (size < 0 || size > MAX_FILE) {
        fclose(fp);

        display_message(NOTICE,
                        "10MB 이하 파일만 전송 가능합니다.");

        return -1;
    }

    buffer = malloc((size_t)size + 1);

    if (buffer == NULL) {
        fclose(fp);
        return -1;
    }

    if (fread(buffer, 1, size, fp) != (size_t)size) {
        free(buffer);
        fclose(fp);

        display_message(NOTICE, "파일 읽기 실패");

        return -1;
    }

    fclose(fp);

    name = strrchr(path, '/');

    if (name == NULL)
        name = path;
    else
        name++;

    if (strlen(name) >= 256) {
        free(buffer);

        display_message(NOTICE, "파일 이름이 너무 깁니다.");

        return -1;
    }

    if (send_request(FILE_DATA, name,
                     buffer, (uint32_t)size) < 0) {

        free(buffer);

        return -1;
    }

    snprintf(msg, sizeof(msg),
             "[파일 송신] %s (%ld bytes)",
             name, size);

    display_message(NOTICE, msg);

    free(buffer);

    return 0;
}

/* 수신 파일 저장 */
void save_file(const char *filename,
               const char *data, int size)
{
    FILE *fp;

    char path[512];
    char final_path[1024];

    const char *name;

    name = strrchr(filename, '/');

    if (name == NULL)
        name = filename;
    else
        name++;

    if (strlen(name) == 0 ||
        strcmp(name, ".") == 0 ||
        strcmp(name, "..") == 0) {

        display_message(NOTICE, "잘못된 파일 이름입니다.");

        return;
    }

    if (mkdir("downloads", 0700) < 0 &&
        errno != EEXIST) {

        display_message(NOTICE, "다운로드 폴더 생성 실패");

        return;
    }

    snprintf(path, sizeof(path), "downloads/XXXXXX");

    int fd = mkstemp(path);

    if (fd < 0) {
        display_message(NOTICE, "파일 생성 실패");

        return;
    }

    fp = fdopen(fd, "wb");

    if (fp == NULL) {
        close(fd);
        unlink(path);

        display_message(NOTICE, "파일 저장 실패");

        return;
    }

    size_t written = fwrite(data, 1, size, fp);

    int result = fclose(fp);

    if (written != (size_t)size || result != 0) {
        unlink(path);

        display_message(NOTICE, "파일 쓰기 실패");

        return;
    }

    snprintf(final_path, sizeof(final_path),
             "%s_%s", path, name);

    /* 기존 파일 덮어쓰기 방지 */
    if (link(path, final_path) == 0) {
        unlink(path);
    } else {
        snprintf(final_path, sizeof(final_path),
                 "%s", path);
    }

    view_received_file(name, final_path, size, display_message);
}

/* =====================================
   TCP 소켓 클라이언트
   ===================================== */

/* 서버 데이터 수신 쓰레드 */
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
                save_file(packet.name, data, (int)packet.size);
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

    display_message(VIEW_DISCONNECTED, "서버와의 연결이 종료되었습니다.");
    return NULL;
}

void disconnect_server(void)
{
    if (sock < 0)
        return;

    shutdown(sock, SHUT_RDWR);
    pthread_join(recv_thread, NULL);
    close(sock);
    sock = -1;
}

int send_request(int type, const char *name, const void *data, uint32_t size)
{
    if (sock < 0) {
        append_chat("먼저 서버에 연결하세요.");
        return -1;
    }

    if (send_packet(sock, type, name, data, size) < 0) {
        shutdown(sock, SHUT_RDWR);
        append_chat("전송에 실패했습니다.");
        return -1;
    }

    return 0;
}

static void connect_clicked(GtkButton *button, gpointer data)
{
    (void)button;
    (void)data;

    if (sock >= 0) {
        append_chat("이미 연결되어 있습니다.");
        return;
    }

    const char *ip = gtk_entry_get_text(GTK_ENTRY(ip_entry));
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);

    if (inet_pton(AF_INET, ip, &address.sin_addr) != 1) {
        append_chat("올바른 IPv4 주소를 입력하세요.");
        return;
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        append_chat("소켓을 만들지 못했습니다.");
        return;
    }

    if (connect(fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        close(fd);
        append_chat("서버에 연결할 수 없습니다.");
        return;
    }

    struct timeval timeout = {5, 0};
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    sock = fd;

    if (pthread_create(&recv_thread, NULL, receive_message, &sock) != 0) {
        close(sock);
        sock = -1;
        append_chat("수신 스레드를 시작할 수 없습니다.");
        return;
    }

    view_connection(&view, "서버 연결됨", TRUE);
}

static void send_entry(GtkWidget *widget, gpointer action)
{
    (void)widget;

    const int type = GPOINTER_TO_INT(action);
    GtkWidget *entry = msg_entry;
    size_t limit = BUF_SIZE;

    if (type == REGISTER) {
        entry = name_entry;
        limit = NAME_SIZE;
    } else if (type == CREATE || type == JOIN) {
        entry = room_entry;
        limit = NAME_SIZE;
    }

    const char *text = gtk_entry_get_text(GTK_ENTRY(entry));
    const size_t length = strlen(text);

    if (length == 0 || length >= limit) {
        append_chat("입력 길이를 확인하세요.");
        return;
    }

    if (send_request(type, "", text, (uint32_t)length) == 0 && type == MESSAGE)
        gtk_entry_set_text(GTK_ENTRY(entry), "");
}

static void leave_clicked(GtkButton *button, gpointer data)
{
    (void)button;
    (void)data;
    send_request(LEAVE, "", NULL, 0);
}

static void file_clicked(GtkButton *button, gpointer data)
{
    (void)button;
    (void)data;

    if (sock < 0) {
        append_chat("먼저 서버에 연결하세요.");
        return;
    }

    GtkWidget *dialog = gtk_file_chooser_dialog_new(
        "보낼 파일 선택", GTK_WINDOW(window), GTK_FILE_CHOOSER_ACTION_OPEN,
        "취소", GTK_RESPONSE_CANCEL, "전송", GTK_RESPONSE_ACCEPT, NULL);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        if (path != NULL) {
            transfer_file(path);
            g_free(path);
        }
    }

    gtk_widget_destroy(dialog);
}

static void close_window(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    disconnect_server();
    gtk_main_quit();
}

int main(int argc, char *argv[])
{
    if (!gtk_init_check(&argc, &argv)) {
        fprintf(stderr, "GTK display is unavailable.\n");
        return 1;
    }

    static const MessengerActions actions = {
        .connect = { G_CALLBACK(connect_clicked), NULL },
        .register_user = { G_CALLBACK(send_entry), GINT_TO_POINTER(REGISTER) },
        .create_room = { G_CALLBACK(send_entry), GINT_TO_POINTER(CREATE) },
        .join = { G_CALLBACK(send_entry), GINT_TO_POINTER(JOIN) },
        .leave = { G_CALLBACK(leave_clicked), NULL },
        .send = { G_CALLBACK(send_entry), GINT_TO_POINTER(MESSAGE) },
        .send_file = { G_CALLBACK(file_clicked), NULL }
    };
    view_build(&view, &actions, G_CALLBACK(close_window));
    window = view.window;
    ip_entry = view.ip;
    name_entry = view.name;
    room_entry = view.room;
    msg_entry = view.message;
    chat_view = view.chat;
    room_view = view.rooms;
    user_view = view.users;
    status_label = view.status;

    gtk_widget_show_all(window);
    gtk_main();
    return 0;
}
