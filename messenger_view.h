#ifndef MESSENGER_VIEW_H
#define MESSENGER_VIEW_H

#include <gtk/gtk.h>
#include <string.h>

enum { VIEW_DISCONNECTED = -1, VIEW_FILE_RECEIVED = -2 };

typedef struct {
    GtkWidget *window;
    GtkWidget *ip;
    GtkWidget *name;
    GtkWidget *room;
    GtkWidget *message;
    GtkWidget *chat;
    GtkWidget *rooms;
    GtkWidget *users;
    GtkWidget *status;
    GtkWidget *room_title;
    GtkWidget *member_count;
} MessengerView;

typedef struct {
    GCallback callback;
    gpointer argument;
} MessengerAction;

typedef struct {
    MessengerAction connect;
    MessengerAction register_user;
    MessengerAction create_room;
    MessengerAction join;
    MessengerAction leave;
    MessengerAction send;
    MessengerAction send_file;
} MessengerActions;

static inline void view_class(GtkWidget *widget, const char *name)
{
    gtk_style_context_add_class(gtk_widget_get_style_context(widget), name);
}

static inline void view_install_style(GdkScreen *screen)
{
    static const char css[] =
        "window.messenger { background-color: #eff4f8; color: #142639; font-size: 13px; }"
        ".messenger .app-bar { background-color: #142c40; color: #fff; "
        "  padding: 15px 19px; border-radius: 13px; }"
        ".messenger .app-name { font-size: 21px; font-weight: bold; color: #fff; }"
        ".messenger .connection { border-radius: 14px; padding: 5px 11px; "
        "  font-size: 12px; background-color: #294659; color: #e3ebf2; }"
        ".messenger .connection.online { background-color: #15574f; color: #ddfff3; }"
        ".messenger .panel { background-color: #fff; border: 1px solid #d8e3eb; "
        "  border-radius: 12px; padding: 10px; }"
        ".messenger .sidebar-title { color: #4f6578; font-size: 12px; font-weight: bold; }"
        ".messenger .room-title { color: #142c40; font-size: 23px; font-weight: bold; }"
        ".messenger .member-count { background-color: #e5f4f1; color: #19594f; "
        "  border-radius: 12px; padding: 4px 9px; font-weight: bold; }"
        ".messenger entry { background-color: #f9fbfd; background-image: none; "
        "  border: 1px solid #cbd9e4; color: #142639; border-radius: 8px; padding: 3px 8px; "
        "  min-height: 26px; box-shadow: none; }"
        ".messenger entry:focus { border-color: #168176; }"
        ".messenger button { background-color: #f4f8fb; background-image: none; color: #24435b; "
        "  border: 1px solid #ccdae6; border-radius: 8px; box-shadow: none; padding: 3px 10px; "
        "  min-height: 26px; font-weight: bold; }"
        ".messenger button:hover { background-color: #e6eef6; }"
        ".messenger button.primary { background-color: #126b60; border-color: #126b60; color: #fff; }"
        ".messenger button.primary:hover { background-color: #0f5b52; }"
        ".messenger button:focus { outline-color: #34887f; }"
        ".messenger textview, .messenger textview text { background-color: #fff; color: #20374a; }"
        ".messenger .list-view, .messenger .list-view text { background-color: #f3f7fa; }";

    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(screen, GTK_STYLE_PROVIDER(provider),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
}

static inline GtkWidget *view_label(const char *text, const char *style)
{
    GtkWidget *label = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    view_class(label, style);
    return label;
}

static inline GtkWidget *view_entry(GtkWidget *row, const char *hint, int chars)
{
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), hint);
    gtk_entry_set_width_chars(GTK_ENTRY(entry), chars);
    gtk_box_pack_start(GTK_BOX(row), entry, TRUE, TRUE, 0);
    return entry;
}

static inline void view_button(GtkWidget *row, const char *title,
                               MessengerAction action, gboolean primary)
{
    GtkWidget *button = gtk_button_new_with_label(title);
    if (primary)
        view_class(button, "primary");
    g_signal_connect(button, "clicked", action.callback, action.argument);
    gtk_box_pack_start(GTK_BOX(row), button, FALSE, FALSE, 0);
}

static inline GtkWidget *view_text(GtkWidget *box, gboolean list)
{
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);

    GtkWidget *text = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(text), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(text), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(text), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(text), list ? 8 : 5);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(text), list ? 8 : 5);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(text), list ? 7 : 12);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(text), 8);
    if (list) {
        view_class(text, "list-view");
        gtk_text_view_set_pixels_below_lines(GTK_TEXT_VIEW(text), 4);
    }
    gtk_container_add(GTK_CONTAINER(scroll), text);
    return text;
}

static inline void view_chat_tags(GtkWidget *chat)
{
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(chat));
    gtk_text_buffer_create_tag(buffer, "message", "foreground", "#152f46",
                               "pixels-above-lines", 5, "pixels-below-lines", 7, NULL);
    gtk_text_buffer_create_tag(buffer, "notice", "foreground", "#4f677a",
                               "scale", 0.90, "pixels-below-lines", 4, NULL);
    gtk_text_buffer_create_tag(buffer, "file-title", "paragraph-background", "#e5f3f0",
                               "foreground", "#155046", "weight", PANGO_WEIGHT_BOLD,
                               "left-margin", 12, "right-margin", 12,
                               "pixels-above-lines", 10, "pixels-below-lines", 3, NULL);
    gtk_text_buffer_create_tag(buffer, "file-path", "paragraph-background", "#e5f3f0",
                               "foreground", "#254b58", "scale", 0.92,
                               "left-margin", 12, "right-margin", 12,
                               "pixels-below-lines", 10, NULL);
}

static inline void view_chat_append(MessengerView *view, const char *text, const char *tag)
{
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view->chat));
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(buffer, &end);
    const char *split = strcmp(tag, "file-title") == 0 ? strchr(text, '\n') : NULL;
    if (split) {
        gtk_text_buffer_insert_with_tags_by_name(buffer, &end, text, split - text + 1,
                                                 tag, NULL);
        gtk_text_buffer_insert_with_tags_by_name(buffer, &end, split + 1, -1,
                                                 "file-path", NULL);
        gtk_text_buffer_insert_with_tags_by_name(buffer, &end, "\n", 1,
                                                 "file-path", NULL);
    } else {
        gtk_text_buffer_insert_with_tags_by_name(buffer, &end, text, -1, tag, NULL);
        gtk_text_buffer_insert_with_tags_by_name(buffer, &end, "\n", 1, tag, NULL);
    }
    gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(view->chat), &end, 0, FALSE, 0, 0);
}

static inline void view_received_file(const char *name, const char *path, int size,
                                      void (*display)(int, const char *))
{
    char *label = g_strdelimit(g_strdup(name), "\r\n", ' ');
    char *location = g_strdelimit(g_strdup(path), "\r\n", ' ');
    char *length = g_format_size_full(size, G_FORMAT_SIZE_IEC_UNITS);
    char *message = g_strdup_printf("[파일 수신] %s  ·  %s\n저장 위치  %s",
                                    label, length, location);
    display(VIEW_FILE_RECEIVED, message);
    g_free(message);
    g_free(length);
    g_free(location);
    g_free(label);
}

static inline void view_room(MessengerView *view, const char *name)
{
    gtk_label_set_text(GTK_LABEL(view->room_title), *name ? name : "입장한 방 없음");
}

static inline void view_count(MessengerView *view, const char *users)
{
    unsigned count = 0;
    for (const char *p = users; *p; p++)
        count += *p == '\n' && p > users && p[-1] != '\n';
    char text[40];
    g_snprintf(text, sizeof(text), "참여자 %u명", count);
    gtk_label_set_text(GTK_LABEL(view->member_count), text);
}

static inline void view_connection(MessengerView *view, const char *text, gboolean online)
{
    gtk_label_set_text(GTK_LABEL(view->status), text);
    GtkStyleContext *style = gtk_widget_get_style_context(view->status);
    if (online)
        gtk_style_context_add_class(style, "online");
    else
        gtk_style_context_remove_class(style, "online");
}

static inline void view_build(MessengerView *view, const MessengerActions *actions,
                              GCallback destroy)
{
    view->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(view->window), "CSE GUI Messenger");
    gtk_window_set_default_size(GTK_WINDOW(view->window), 940, 645);
    gtk_container_set_border_width(GTK_CONTAINER(view->window), 15);
    g_signal_connect(view->window, "destroy", destroy, NULL);
    view_class(view->window, "messenger");
    view_install_style(gtk_widget_get_screen(view->window));

    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 11);
    gtk_container_add(GTK_CONTAINER(view->window), page);

    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    view_class(header, "app-bar");
    gtk_box_pack_start(GTK_BOX(page), header, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(header), view_label("CSE GUI Messenger", "app-name"),
                       TRUE, TRUE, 0);
    view->status = view_label("서버 연결 대기", "connection");
    gtk_box_pack_end(GTK_BOX(header), view->status, FALSE, FALSE, 0);

    GtkWidget *session = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 7);
    view_class(session, "panel");
    gtk_box_pack_start(GTK_BOX(page), session, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(session), view_label("서버 IP", "sidebar-title"), FALSE, FALSE, 0);
    view->ip = view_entry(session, "서버 IPv4 주소", 13);
    gtk_entry_set_text(GTK_ENTRY(view->ip), "127.0.0.1");
    view_button(session, "연결", actions->connect, FALSE);
    gtk_box_pack_start(GTK_BOX(session), view_label("사용자 이름", "sidebar-title"), FALSE, FALSE, 5);
    view->name = view_entry(session, "사용자 이름", 10);
    view_button(session, "등록", actions->register_user, FALSE);

    GtkWidget *body = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 11);
    gtk_box_pack_start(GTK_BOX(page), body, TRUE, TRUE, 0);
    GtkWidget *sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_size_request(sidebar, 232, -1);
    view_class(sidebar, "panel");
    gtk_box_pack_start(GTK_BOX(body), sidebar, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(sidebar), view_label("채팅방", "sidebar-title"), FALSE, FALSE, 0);
    view->rooms = view_text(sidebar, TRUE);
    GtkWidget *room_input = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_pack_start(GTK_BOX(sidebar), room_input, FALSE, FALSE, 0);
    view->room = view_entry(room_input, "채팅방 이름", 8);
    GtkWidget *room_buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    gtk_box_pack_start(GTK_BOX(sidebar), room_buttons, FALSE, FALSE, 0);
    view_button(room_buttons, "만들기", actions->create_room, FALSE);
    view_button(room_buttons, "입장", actions->join, FALSE);
    view_button(room_buttons, "퇴장", actions->leave, FALSE);
    gtk_box_pack_start(GTK_BOX(sidebar), view_label("현재 방 참여자", "sidebar-title"),
                       FALSE, FALSE, 0);
    view->users = view_text(sidebar, TRUE);

    GtkWidget *chat_panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    view_class(chat_panel, "panel");
    gtk_box_pack_start(GTK_BOX(body), chat_panel, TRUE, TRUE, 0);
    GtkWidget *room_header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(chat_panel), room_header, FALSE, FALSE, 0);
    view->room_title = view_label("입장한 방 없음", "room-title");
    gtk_label_set_ellipsize(GTK_LABEL(view->room_title), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(room_header), view->room_title, TRUE, TRUE, 2);
    view->member_count = view_label("참여자 0명", "member-count");
    gtk_box_pack_end(GTK_BOX(room_header), view->member_count, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(chat_panel), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL),
                       FALSE, FALSE, 0);
    view->chat = view_text(chat_panel, FALSE);
    view_chat_tags(view->chat);

    GtkWidget *composer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 7);
    gtk_box_pack_start(GTK_BOX(chat_panel), composer, FALSE, FALSE, 0);
    view->message = view_entry(composer, "메시지 입력", 12);
    g_signal_connect(view->message, "activate", actions->send.callback, actions->send.argument);
    view_button(composer, "파일 보내기", actions->send_file, FALSE);
    view_button(composer, "전송", actions->send, TRUE);
}

#endif

