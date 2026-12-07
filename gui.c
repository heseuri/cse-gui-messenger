
#include "common.h"
#include "messenger_view.h"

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

typedef struct {
    int type;
    char *text;
} DisplayData;

void set_text(GtkWidget *view, const char *text)
{
    GtkTextBuffer *buffer;

    buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));

    gtk_text_buffer_set_text(buffer, text, -1);
}

/* 채팅 내용 추가 */
void append_chat(const char *text)
{
    view_chat_append(&view, text, "notice");
}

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

/* 수신 쓰레드에서 GUI로 데이터 전달 */
void display_message(int type, const char *text)
{
    DisplayData *data = g_malloc(sizeof(DisplayData));

    data->type = type;
    data->text = g_utf8_make_valid(text, -1);

    g_idle_add(update_display, data);
}

/* 서버 연결 버튼 */
void connect_clicked(GtkWidget *widget, gpointer data)
{
    const char *ip;

    ip = gtk_entry_get_text(GTK_ENTRY(ip_entry));

    if (connect_server(ip) == 0) {
        view_connection(&view, "서버 연결됨", TRUE);
    } else {
        append_chat("서버 연결 실패 또는 이미 연결된 상태입니다.");
    }
}

/* 사용자 등록 버튼 */
void register_clicked(GtkWidget *widget, gpointer data)
{
    const char *name;

    name = gtk_entry_get_text(GTK_ENTRY(name_entry));

    if (strlen(name) == 0 || strlen(name) >= NAME_SIZE) {
        append_chat("사용자 이름을 확인하세요.");
        return;
    }

    send_request(REGISTER, "", name, strlen(name));
}

/* 채팅방 생성 버튼 */
void create_clicked(GtkWidget *widget, gpointer data)
{
    const char *room;

    room = gtk_entry_get_text(GTK_ENTRY(room_entry));

    if (strlen(room) == 0 || strlen(room) >= NAME_SIZE) {
        append_chat("채팅방 이름을 확인하세요.");
        return;
    }

    send_request(CREATE, "", room, strlen(room));
}

/* 채팅방 입장 버튼 */
void join_clicked(GtkWidget *widget, gpointer data)
{
    const char *room;

    room = gtk_entry_get_text(GTK_ENTRY(room_entry));

    if (strlen(room) == 0)
        return;

    send_request(JOIN, "", room, strlen(room));
}

/* 채팅방 퇴장 버튼 */
void leave_clicked(GtkWidget *widget, gpointer data)
{
    send_request(LEAVE, "", NULL, 0);
}

/* 메시지 전송 버튼 */
void message_clicked(GtkWidget *widget, gpointer data)
{
    const char *msg;

    msg = gtk_entry_get_text(GTK_ENTRY(msg_entry));

    if (strlen(msg) == 0)
        return;

    if (strlen(msg) >= BUF_SIZE) {
        append_chat("메시지가 너무 깁니다.");
        return;
    }

    if (send_request(MESSAGE, "", msg, strlen(msg)) == 0)
        gtk_entry_set_text(GTK_ENTRY(msg_entry), "");
}

/* 파일 선택 버튼 */
void file_clicked(GtkWidget *widget, gpointer data)
{
    GtkWidget *dialog;

    dialog = gtk_file_chooser_dialog_new(
             "파일 선택",
             GTK_WINDOW(window),
             GTK_FILE_CHOOSER_ACTION_OPEN,
             "취소", GTK_RESPONSE_CANCEL,
             "전송", GTK_RESPONSE_ACCEPT,
             NULL);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) ==
        GTK_RESPONSE_ACCEPT) {

        char *path;

        path = gtk_file_chooser_get_filename(
               GTK_FILE_CHOOSER(dialog));

        if (path != NULL) {
            transfer_file(path);
            g_free(path);
        }
    }

    gtk_widget_destroy(dialog);
}

void display_received_file(const char *name, const char *path, int size)
{
    view_received_file(name, path, size, display_message);
}

void run_gui(int argc, char *argv[])
{
    gtk_init(&argc, &argv);

    static const MessengerActions actions = {
        .connect = { G_CALLBACK(connect_clicked), NULL },
        .register_user = { G_CALLBACK(register_clicked), NULL },
        .create_room = { G_CALLBACK(create_clicked), NULL },
        .join = { G_CALLBACK(join_clicked), NULL },
        .leave = { G_CALLBACK(leave_clicked), NULL },
        .send = { G_CALLBACK(message_clicked), NULL },
        .send_file = { G_CALLBACK(file_clicked), NULL }
    };
    view_build(&view, &actions, G_CALLBACK(gtk_main_quit));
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
}
