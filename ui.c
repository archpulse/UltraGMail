/*
 * ╔══════════════════════════════════════════════════╗
 * ║  UltraGMail v3.0 — ui.c                          ║
 * ║  GTK4 Messenger UI with lazy body loading        ║
 * ╚══════════════════════════════════════════════════╝
 */
#include "ultragmail.h"
#include <unistd.h>

/* ═══════════════  CSS Theme  ═══════════════════════ */
static const char *UM_CSS =
"window {"
"  background-color: #0d1117;"
"}"
".header-bar {"
"  background: linear-gradient(135deg, #1a1a2e 0%, #16213e 50%, #0f3460 100%);"
"  padding: 12px 20px;"
"  border-bottom: 1px solid #30363d;"
"}"
".header-title {"
"  color: #e6edf3;"
"  font-size: 18px;"
"  font-weight: 800;"
"  letter-spacing: 2px;"
"  font-family: 'JetBrains Mono', 'Fira Code', monospace;"
"}"
".header-subtitle {"
"  color: #7d8590;"
"  font-size: 11px;"
"  font-family: 'Inter', sans-serif;"
"}"
/* ── Sidebar ── */
".sidebar {"
"  background-color: #0d1117;"
"  border-right: 1px solid #21262d;"
"  min-width: 300px;"
"}"
".sidebar-header {"
"  background-color: #161b22;"
"  padding: 16px;"
"  border-bottom: 1px solid #21262d;"
"}"
".sidebar-header label {"
"  color: #c9d1d9;"
"  font-size: 14px;"
"  font-weight: 700;"
"}"
".chat-row {"
"  padding: 12px 16px;"
"  border-bottom: 1px solid #21262d;"
"  transition: background-color 200ms;"
"}"
".chat-row:hover {"
"  background-color: #161b22;"
"}"
"row:selected .chat-row {"
"  background-color: #1f6feb22;"
"  border-left: 3px solid #58a6ff;"
"}"
".chat-name {"
"  color: #e6edf3;"
"  font-size: 14px;"
"  font-weight: 600;"
"  font-family: 'Inter', sans-serif;"
"}"
".chat-snippet {"
"  color: #7d8590;"
"  font-size: 12px;"
"  font-family: 'Inter', sans-serif;"
"}"
".chat-time {"
"  color: #58a6ff;"
"  font-size: 11px;"
"  font-family: 'JetBrains Mono', monospace;"
"}"
".chat-unread {"
"  background-color: #58a6ff;"
"  color: #0d1117;"
"  border-radius: 10px;"
"  padding: 2px 8px;"
"  font-size: 11px;"
"  font-weight: 700;"
"  min-width: 20px;"
"}"
/* ── Chat panel ── */
".chat-panel {"
"  background-color: #0d1117;"
"}"
".chat-panel-header {"
"  background-color: #161b22;"
"  padding: 12px 20px;"
"  border-bottom: 1px solid #21262d;"
"}"
".contact-name-big {"
"  color: #e6edf3;"
"  font-size: 16px;"
"  font-weight: 700;"
"  font-family: 'Inter', sans-serif;"
"}"
".contact-email {"
"  color: #7d8590;"
"  font-size: 12px;"
"}"
".msg-area {"
"  background-color: #0d1117;"
"  padding: 16px;"
"}"
/* ── Message bubbles ── */
".bubble-incoming {"
"  background-color: #161b22;"
"  border: 1px solid #30363d;"
"  border-radius: 16px 16px 16px 4px;"
"  padding: 10px 14px;"
"  margin: 4px 80px 4px 8px;"
"}"
".bubble-outgoing {"
"  background-color: #1f6feb;"
"  border-radius: 16px 16px 4px 16px;"
"  padding: 10px 14px;"
"  margin: 4px 8px 4px 80px;"
"}"
".bubble-incoming label {"
"  color: #e6edf3;"
"  font-size: 13px;"
"}"
".bubble-outgoing label {"
"  color: #ffffff;"
"  font-size: 13px;"
"}"
".bubble-time {"
"  color: #7d8590;"
"  font-size: 10px;"
"  font-family: 'JetBrains Mono', monospace;"
"}"
".bubble-time-out {"
"  color: #ffffffaa;"
"  font-size: 10px;"
"  font-family: 'JetBrains Mono', monospace;"
"}"
".bubble-subject {"
"  font-weight: 700;"
"  font-size: 12px;"
"}"
/* ── Loading indicator ── */
".loading-indicator {"
"  color: #58a6ff;"
"  font-size: 14px;"
"  font-family: 'JetBrains Mono', monospace;"
"  padding: 20px;"
"}"
/* ── Load more button ── */
".load-more-btn {"
"  background-color: #161b22;"
"  color: #58a6ff;"
"  border: 1px solid #30363d;"
"  border-radius: 8px;"
"  padding: 8px 16px;"
"  font-size: 12px;"
"  font-weight: 600;"
"  margin: 8px 16px;"
"}"
".load-more-btn:hover {"
"  background-color: #1f6feb22;"
"  border-color: #58a6ff;"
"}"
/* ── Input area ── */
".input-area {"
"  background-color: #161b22;"
"  padding: 12px 16px;"
"  border-top: 1px solid #21262d;"
"}"
".input-field {"
"  background-color: #0d1117;"
"  color: #e6edf3;"
"  border: 1px solid #30363d;"
"  border-radius: 20px;"
"  padding: 8px 16px;"
"  font-size: 14px;"
"  font-family: 'Inter', sans-serif;"
"  caret-color: #58a6ff;"
"  min-height: 20px;"
"}"
".input-field:focus {"
"  border-color: #58a6ff;"
"  box-shadow: 0 0 0 2px rgba(88,166,255,0.15);"
"}"
".send-button {"
"  background: linear-gradient(135deg, #1f6feb, #58a6ff);"
"  color: white;"
"  border: none;"
"  border-radius: 20px;"
"  padding: 8px 20px;"
"  font-weight: 700;"
"  font-size: 14px;"
"  min-width: 60px;"
"}"
".send-button:hover {"
"  background: linear-gradient(135deg, #388bfd, #79c0ff);"
"}"
/* ── Empty state ── */
".empty-state {"
"  background-color: #0d1117;"
"}"
".empty-icon {"
"  color: #30363d;"
"  font-size: 64px;"
"}"
".empty-text {"
"  color: #7d8590;"
"  font-size: 16px;"
"  font-family: 'Inter', sans-serif;"
"}"
/* ── Status bar ── */
".status-bar {"
"  background-color: #161b22;"
"  padding: 4px 16px;"
"  border-top: 1px solid #21262d;"
"}"
".status-bar label {"
"  color: #7d8590;"
"  font-size: 11px;"
"  font-family: 'JetBrains Mono', monospace;"
"}"
/* ── Scrollbar styling ── */
"scrollbar slider {"
"  background-color: #30363d;"
"  border-radius: 4px;"
"  min-width: 6px;"
"}"
"scrollbar slider:hover {"
"  background-color: #484f58;"
"}"
".attach-button {"
"  background-color: transparent;"
"  color: #7d8590;"
"  border: none;"
"  font-size: 16px;"
"  padding: 8px;"
"}"
".attach-button:hover {"
"  color: #58a6ff;"
"}"
".subj-field {"
"  background-color: #0d1117;"
"  color: #e6edf3;"
"  border: none;"
"  border-radius: 0;"
"  border-bottom: 1px solid #30363d;"
"  padding: 8px 16px;"
"  font-size: 12px;"
"  font-family: 'Inter', sans-serif;"
"}"
".attach-ready {"
"  color: #3fb950;"
"  font-size: 10px;"
"  font-weight: 700;"
"}"
;

/* ═══════════════  Helper: create avatar circle  ═══ */
static GtkWidget *make_avatar(const char *name) {
    char letter[4] = "?";
    if (name && name[0]) {
        letter[0] = g_ascii_toupper(name[0]);
        letter[1] = '\0';
    }
    GtkWidget *lbl = gtk_label_new(letter);
    gtk_widget_set_size_request(lbl, 42, 42);
    gtk_widget_set_halign(lbl, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(lbl, GTK_ALIGN_CENTER);

    unsigned h = (unsigned)(letter[0] * 37) % 360;
    char css_name[32];
    snprintf(css_name, sizeof(css_name), "avatar-%c", g_ascii_tolower(letter[0]));
    gtk_widget_set_name(lbl, css_name);

    char css[512];
    snprintf(css, sizeof(css),
        "#%s { background-color: hsl(%u, 60%%, 35%%); color: white;"
        " border-radius: 21px; font-size: 16px; font-weight: 700;"
        " font-family: 'Inter', sans-serif; }", css_name, h);
    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_string(prov, css);
    gtk_style_context_add_provider_for_display(
        gdk_display_get_default(),
        GTK_STYLE_PROVIDER(prov),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
    return lbl;
}

/* ═══════════════  Build chat row for sidebar  ═════ */
static GtkWidget *make_chat_row(Chat *c) {
    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(outer, "chat-row");

    gtk_box_append(GTK_BOX(outer), make_avatar(c->display_name));

    GtkWidget *mid = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_hexpand(mid, TRUE);

    GtkWidget *name_lbl = gtk_label_new(c->display_name);
    gtk_widget_add_css_class(name_lbl, "chat-name");
    gtk_label_set_xalign(GTK_LABEL(name_lbl), 0);
    gtk_label_set_ellipsize(GTK_LABEL(name_lbl), PANGO_ELLIPSIZE_END);
    gtk_box_append(GTK_BOX(mid), name_lbl);

    GtkWidget *snip_lbl = gtk_label_new(c->last_snippet[0] ? c->last_snippet : "No messages");
    gtk_widget_add_css_class(snip_lbl, "chat-snippet");
    gtk_label_set_xalign(GTK_LABEL(snip_lbl), 0);
    gtk_label_set_ellipsize(GTK_LABEL(snip_lbl), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(snip_lbl), 30);
    gtk_box_append(GTK_BOX(mid), snip_lbl);

    gtk_box_append(GTK_BOX(outer), mid);

    GtkWidget *right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_valign(right, GTK_ALIGN_CENTER);

    char tbuf[32] = "";
    if (c->last_time > 0) time_short(c->last_time, tbuf, sizeof(tbuf));
    GtkWidget *time_lbl = gtk_label_new(tbuf);
    gtk_widget_add_css_class(time_lbl, "chat-time");
    gtk_box_append(GTK_BOX(right), time_lbl);

    if (c->unread > 0) {
        char ubuf[16];
        snprintf(ubuf, sizeof(ubuf), "%d", c->unread);
        GtkWidget *badge = gtk_label_new(ubuf);
        gtk_widget_add_css_class(badge, "chat-unread");
        gtk_widget_set_halign(badge, GTK_ALIGN_END);
        gtk_box_append(GTK_BOX(right), badge);
    }
    gtk_box_append(GTK_BOX(outer), right);

    return outer;
}

/* ═══════════════  Refresh chat list  ══════════════ */
void ui_refresh_chatlist(App *app) {
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(GTK_WIDGET(app->chat_listbox))))
        gtk_list_box_remove(GTK_LIST_BOX(app->chat_listbox), child);

    pthread_mutex_lock(&app->mtx);
    for (int i = 0; i < app->chat_count; i++) {
        GtkWidget *row_content = make_chat_row(&app->chats[i]);
        gtk_list_box_append(GTK_LIST_BOX(app->chat_listbox), row_content);
    }
    pthread_mutex_unlock(&app->mtx);

    /* Re-select */
    if (app->selected >= 0 && app->selected < app->chat_count) {
        GtkListBoxRow *row = gtk_list_box_get_row_at_index(
            GTK_LIST_BOX(app->chat_listbox), app->selected);
        if (row) gtk_list_box_select_row(GTK_LIST_BOX(app->chat_listbox), row);
    }

    /* Show/hide "Load more" based on whether there are more UIDs to fetch */
    if (app->load_more_btn) {
        int has_more = (app->oldest_uid_idx > 0);
        gtk_widget_set_visible(app->load_more_btn, has_more);
    }
}

/* ═══════════════  Loading indicator  ══════════════ */
void ui_show_loading(App *app, int show) {
    if (app->loading_label)
        gtk_widget_set_visible(app->loading_label, show);
}

/* ═══════════════  Body fetch thread context  ══════ */
typedef struct {
    App *app;
    int  chat_idx;
} BodyFetchCtx;

/* Called on main thread after body fetch completes */
static void on_body_fetched(gpointer ud) {
    App *app = (App *)ud;
    app->loading_body = 0;
    ui_show_loading(app, 0);
    ui_refresh_messages(app);
    ui_show_status(app, "✓ Messages loaded");
}

/* Background thread: fetch bodies for all messages in the selected chat */
static void *body_fetch_thread(void *arg) {
    BodyFetchCtx *ctx = (BodyFetchCtx *)arg;
    App *app = ctx->app;
    int chat_idx = ctx->chat_idx;
    free(ctx);

    pthread_mutex_lock(&app->mtx);
    if (chat_idx < 0 || chat_idx >= app->chat_count) {
        pthread_mutex_unlock(&app->mtx);
        return NULL;
    }

    /* Collect UIDs that need body fetching */
    int uids_to_fetch[256];
    Message *msgs_to_update[256];
    int fetch_count = 0;

    Message *m = app->chats[chat_idx].head;
    while (m && fetch_count < 256) {
        if (!m->body_loaded && m->uid > 0) {
            uids_to_fetch[fetch_count] = m->uid;
            msgs_to_update[fetch_count] = m;
            fetch_count++;
        }
        m = m->next;
    }
    pthread_mutex_unlock(&app->mtx);

    /* Fetch each body (outside the mutex) */
    for (int i = 0; i < fetch_count && app->running; i++) {
        uint8_t *img_data = NULL;
        size_t img_len = 0;
        char *body = imap_fetch_body(app, uids_to_fetch[i], &img_data, &img_len);

        pthread_mutex_lock(&app->mtx);
        if (body) {
            free(msgs_to_update[i]->body);
            msgs_to_update[i]->body = body;
        } else {
            msgs_to_update[i]->body = strdup("[No text content]");
        }
        if (img_len > 0 && img_data) {
            free(msgs_to_update[i]->img_data);
            msgs_to_update[i]->img_data = img_data;
            msgs_to_update[i]->img_len = img_len;
        }
        msgs_to_update[i]->body_loaded = 1;
        pthread_mutex_unlock(&app->mtx);
    }

    /* Schedule UI update on main thread */
    g_idle_add_once((GSourceOnceFunc)(void(*)(void))on_body_fetched, app);
    return NULL;
}

/* Trigger body fetch for the selected chat (non-blocking) */
static void trigger_body_fetch(App *app) {
    if (app->loading_body) return;
    if (app->selected < 0 || app->selected >= app->chat_count) return;

    /* Check if any messages need body loading */
    int needs_fetch = 0;
    pthread_mutex_lock(&app->mtx);
    Message *m = app->chats[app->selected].head;
    while (m) {
        if (!m->body_loaded && m->uid > 0) { needs_fetch = 1; break; }
        m = m->next;
    }
    pthread_mutex_unlock(&app->mtx);

    if (!needs_fetch) return;

    app->loading_body = 1;
    ui_show_loading(app, 1);
    ui_show_status(app, "⏳ Loading messages...");

    BodyFetchCtx *ctx = malloc(sizeof(BodyFetchCtx));
    ctx->app = app;
    ctx->chat_idx = app->selected;

    pthread_t tid;
    pthread_create(&tid, NULL, body_fetch_thread, ctx);
    pthread_detach(tid);
}

/* ═══════════════  Refresh message view  ═══════════ */

static void on_html_open_clicked(GtkButton *btn, gpointer ud) {
    App *app = (App *)ud;
    const char *html = (const char *)g_object_get_data(G_OBJECT(btn), "html_body");
    if (!html) return;
    
    char **p1 = g_strsplit(html, "src=\"//", -1);
    char *h1 = g_strjoinv("src=\"https://", p1);
    g_strfreev(p1);
    
    char **p2 = g_strsplit(h1, "href=\"//", -1);
    char *h2 = g_strjoinv("href=\"https://", p2);
    g_strfreev(p2);
    
    char **p3 = g_strsplit(h2, "src='//", -1);
    char *h3 = g_strjoinv("src='https://", p3);
    g_strfreev(p3);
    
    char **p4 = g_strsplit(h3, "href='//", -1);
    char *h4 = g_strjoinv("href='https://", p4);
    g_strfreev(p4);

    FILE *f = fopen("/tmp/ultramail_render.html", "w");
    if (f) {
        fwrite(h4, 1, strlen(h4), f);
        fclose(f);
        system("xdg-open /tmp/ultramail_render.html >/dev/null 2>&1 &");
        ui_show_status(app, "🌐 Opening in external browser...");
    }
    
    g_free(h1);
    g_free(h2);
    g_free(h3);
    g_free(h4);
}

void ui_refresh_messages(App *app) {
    /* Clear */
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(app->msg_box)))
        gtk_box_remove(GTK_BOX(app->msg_box), child);

    if (app->selected < 0 || app->selected >= app->chat_count) {
        gtk_stack_set_visible_child_name(GTK_STACK(app->stack), "empty");
        return;
    }
    gtk_stack_set_visible_child_name(GTK_STACK(app->stack), "chat");

    pthread_mutex_lock(&app->mtx);
    Chat *c = &app->chats[app->selected];

    gtk_label_set_text(GTK_LABEL(app->contact_label), c->display_name);

    Message *m = c->head;
    while (m) {
        GtkWidget *bub = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_add_css_class(bub, m->outgoing ? "bubble-outgoing" : "bubble-incoming");

        int is_html = (m->body && (strcasestr(m->body, "<html") || strcasestr(m->body, "<div") || strcasestr(m->body, "<body")));

        /* Subject */
        if (m->subject[0] && (!m->body || strcmp(m->subject, m->body) != 0)) {
            char subj_display[UM_MAX_SUBJECT + 8];
            snprintf(subj_display, sizeof(subj_display), "📧 %.500s", m->subject);
            GtkWidget *subj_lbl = gtk_label_new(subj_display);
            gtk_label_set_wrap(GTK_LABEL(subj_lbl), TRUE);
            gtk_label_set_xalign(GTK_LABEL(subj_lbl), 0);
            gtk_label_set_wrap_mode(GTK_LABEL(subj_lbl), PANGO_WRAP_WORD_CHAR);
            gtk_widget_add_css_class(subj_lbl, "bubble-subject");

            GtkWidget *subj_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
            gtk_box_append(GTK_BOX(subj_hbox), subj_lbl);
            gtk_widget_set_hexpand(subj_lbl, TRUE);
            
            if (is_html) {
                GtkWidget *btn = gtk_button_new_with_label("[↗]");
                gtk_widget_add_css_class(btn, "flat");
                g_object_set_data(G_OBJECT(btn), "html_body", (gpointer)m->body);
                g_signal_connect(btn, "clicked", G_CALLBACK(on_html_open_clicked), app);
                gtk_box_append(GTK_BOX(subj_hbox), btn);
            }
            gtk_box_append(GTK_BOX(bub), subj_hbox);
        } else if (is_html) {
            GtkWidget *hdr_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
            GtkWidget *spacer = gtk_label_new("");
            gtk_widget_set_hexpand(spacer, TRUE);
            gtk_box_append(GTK_BOX(hdr_hbox), spacer);
            GtkWidget *btn = gtk_button_new_with_label("[↗]");
            gtk_widget_add_css_class(btn, "flat");
            g_object_set_data(G_OBJECT(btn), "html_body", (gpointer)m->body);
            g_signal_connect(btn, "clicked", G_CALLBACK(on_html_open_clicked), app);
            gtk_box_append(GTK_BOX(hdr_hbox), btn);
            gtk_box_append(GTK_BOX(bub), hdr_hbox);
        }

        /* Body — show loading state or actual content */
        const char *body_text;
        if (!m->body_loaded) {
            body_text = "⏳ Loading...";
        } else {
            body_text = m->body ? m->body : "[Empty]";
        }

        GtkWidget *body_lbl = gtk_label_new(NULL);
        char *mbody;
        if (m->body_loaded && is_html) {
            mbody = html_to_pango(body_text);
        } else {
            mbody = markup_links(body_text);
        }
        gtk_label_set_markup(GTK_LABEL(body_lbl), mbody);
        g_free(mbody);

        gtk_label_set_wrap(GTK_LABEL(body_lbl), TRUE);
        gtk_label_set_xalign(GTK_LABEL(body_lbl), 0);
        gtk_label_set_wrap_mode(GTK_LABEL(body_lbl), PANGO_WRAP_WORD_CHAR);
        gtk_label_set_selectable(GTK_LABEL(body_lbl), TRUE);
        gtk_box_append(GTK_BOX(bub), body_lbl);

        /* New: Image attachment */
        if (m->img_len > 0 && m->img_data) {
            GBytes *b = g_bytes_new(m->img_data, m->img_len);
            GdkTexture *tex = gdk_texture_new_from_bytes(b, NULL);
            if (tex) {
                GtkWidget *pic = gtk_picture_new_for_paintable(GDK_PAINTABLE(tex));
                gtk_widget_set_size_request(pic, 250, 200); /* fixed width/height limit */
                gtk_widget_set_hexpand(pic, TRUE);
                gtk_picture_set_keep_aspect_ratio(GTK_PICTURE(pic), TRUE);
                gtk_widget_set_margin_top(pic, 8);
                gtk_box_append(GTK_BOX(bub), pic);
                g_object_unref(tex);
            } else {
                g_printerr("Failed to load texture from %zu bytes\n", m->img_len);
            }
            g_bytes_unref(b);
        }

        /* Time */
        char tbuf[32];
        time_short(m->timestamp, tbuf, sizeof(tbuf));
        GtkWidget *time_lbl = gtk_label_new(tbuf);
        gtk_widget_add_css_class(time_lbl, m->outgoing ? "bubble-time-out" : "bubble-time");
        gtk_label_set_xalign(GTK_LABEL(time_lbl), m->outgoing ? 1.0f : 0.0f);
        gtk_box_append(GTK_BOX(bub), time_lbl);

        gtk_widget_set_halign(bub, m->outgoing ? GTK_ALIGN_END : GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(app->msg_box), bub);

        m = m->next;
    }
    c->unread = 0;
    pthread_mutex_unlock(&app->mtx);

    /* Scroll to bottom */
    GtkAdjustment *adj = gtk_scrolled_window_get_vadjustment(
        GTK_SCROLLED_WINDOW(app->msg_area));
    gtk_adjustment_set_value(adj, gtk_adjustment_get_upper(adj));
}

void ui_show_status(App *app, const char *msg) {
    if (app->status_label)
        gtk_label_set_text(GTK_LABEL(app->status_label), msg);
}

/* ═══════════════  Chat selection callback  ═════════ */
static void on_chat_selected(GtkListBox *box G_GNUC_UNUSED, GtkListBoxRow *row, gpointer ud) {
    App *app = (App *)ud;
    if (!row) { app->selected = -1; return; }
    app->selected = gtk_list_box_row_get_index(row);
    ui_refresh_messages(app);

    /* Trigger on-demand body fetch for this chat */
    trigger_body_fetch(app);
}

/* ═══════════════  Send callback  ══════════════════ */

typedef struct {
    App  *app;
    char  to[UM_MAX_ADDR];
    char  subj[UM_MAX_SUBJECT];
    char  body[8192];
    void *attach_data;
    size_t attach_size;
} SendCtx;

static void *send_thread(void *arg) {
    SendCtx *ctx = (SendCtx *)arg;
    App *app = ctx->app;

    if (smtp_send(app, ctx->to, ctx->subj, ctx->body, ctx->attach_data, ctx->attach_size) == 0) {
        g_idle_add_once((GSourceOnceFunc)(void(*)(void))ui_show_status, app);
    }
    free(ctx->attach_data);
    free(ctx);
    return NULL;
}

static void on_clipboard_read_texture(GObject *source, GAsyncResult *res, gpointer ud) {
    App *app = (App *)ud;
    GError *err = NULL;
    GdkTexture *texture = gdk_clipboard_read_texture_finish(GDK_CLIPBOARD(source), res, &err);
    if (!texture) {
        if (err) g_error_free(err);
        return;
    }
    
    GBytes *bytes = gdk_texture_save_to_png_bytes(texture);
    if (bytes) {
        size_t sz = 0;
        const void *data = g_bytes_get_data(bytes, &sz);
        if (data && sz > 0) {
            free(app->attach_data);
            app->attach_data = malloc(sz);
            memcpy(app->attach_data, data, sz);
            app->attach_size = sz;
            gtk_widget_set_visible(app->attach_ready_lbl, TRUE);
        }
        g_bytes_unref(bytes);
    }
    g_object_unref(texture);
}

static void try_attach_clipboard(App *app) {
    GdkClipboard *cb = gtk_widget_get_clipboard(app->window);
    gdk_clipboard_read_texture_async(cb, NULL, on_clipboard_read_texture, app);
}

static void on_attach_clicked(GtkButton *btn G_GNUC_UNUSED, gpointer ud) {
    try_attach_clipboard((App *)ud);
}

static gboolean on_key_pressed(GtkEventControllerKey *ctrl G_GNUC_UNUSED, guint keyval, guint keycode G_GNUC_UNUSED, GdkModifierType state, gpointer ud) {
    App *app = (App *)ud;
    if ((state & GDK_CONTROL_MASK) && (keyval == GDK_KEY_v || keyval == GDK_KEY_V)) {
        try_attach_clipboard(app);
    }
    return FALSE;
}

static void on_send_clicked(GtkButton *btn G_GNUC_UNUSED, gpointer ud) {
    App *app = (App *)ud;
    if (app->selected < 0 || app->selected >= app->chat_count) return;

    const char *text = gtk_editable_get_text(GTK_EDITABLE(app->input_entry));
    if (!text || !text[0]) return;

    Chat *c = &app->chats[app->selected];
    const char *subj_text = gtk_editable_get_text(GTK_EDITABLE(app->subj_entry));

    Message *m = calloc(1, sizeof(Message));
    m->uid = -(int)time(NULL);
    snprintf(m->from, sizeof(m->from), "%s", app->account.email);
    snprintf(m->to,   sizeof(m->to),   "%s", c->email);
    
    if (!subj_text || !subj_text[0]) {
        snprintf(m->subject, sizeof(m->subject), "Re: %s",
                 c->last_snippet[0] ? c->last_snippet : "UltraMail");
    } else {
        snprintf(m->subject, sizeof(m->subject), "%s", subj_text);
    }
    
    m->body = strdup(text);
    m->body_loaded = 1;
    m->timestamp = time(NULL);
    m->outgoing = 1;
    m->read = 1;

    SendCtx *ctx = malloc(sizeof(SendCtx));
    ctx->app = app;
    snprintf(ctx->to, sizeof(ctx->to), "%s", c->email);
    snprintf(ctx->subj, sizeof(ctx->subj), "%s", m->subject);
    snprintf(ctx->body, sizeof(ctx->body), "%s", text);

    if (app->attach_data) {
        ctx->attach_data = malloc(app->attach_size);
        memcpy(ctx->attach_data, app->attach_data, app->attach_size);
        ctx->attach_size = app->attach_size;
        
        m->img_data = malloc(app->attach_size);
        memcpy(m->img_data, app->attach_data, app->attach_size);
        m->img_len = app->attach_size;
        
        free(app->attach_data);
        app->attach_data = NULL;
        app->attach_size = 0;
        gtk_widget_set_visible(app->attach_ready_lbl, FALSE);
    } else {
        ctx->attach_data = NULL;
        ctx->attach_size = 0;
    }

    pthread_mutex_lock(&app->mtx);
    chat_add_msg(app, app->selected, m);
    pthread_mutex_unlock(&app->mtx);

    db_save_message(app, m);

    gtk_editable_set_text(GTK_EDITABLE(app->input_entry), "");
    gtk_editable_set_text(GTK_EDITABLE(app->subj_entry), "");

    ui_refresh_messages(app);
    ui_refresh_chatlist(app);

    ui_show_status(app, "⚡ Sending...");

    pthread_t tid;
    pthread_create(&tid, NULL, send_thread, ctx);
    pthread_detach(tid);
}

static void on_input_activate(GtkEntry *entry G_GNUC_UNUSED, gpointer ud) {
    on_send_clicked(NULL, ud);
}

/* ═══════════════  Load More callback  ═════════════ */

typedef struct {
    App *app;
} LoadMoreCtx;

static void on_load_more_done(gpointer ud) {
    App *app = (App *)ud;
    ui_refresh_chatlist(app);
    ui_show_status(app, "✓ Loaded more messages");
}

static void *load_more_thread(void *arg) {
    LoadMoreCtx *ctx = (LoadMoreCtx *)arg;
    App *app = ctx->app;
    free(ctx);

    int start = app->oldest_uid_idx - UM_PAGE_SIZE;
    if (start < 0) start = 0;
    int count = app->oldest_uid_idx - start;
    if (count <= 0) return NULL;

    imap_fetch_headers(app, start, count);

    g_idle_add_once((GSourceOnceFunc)(void(*)(void))on_load_more_done, app);
    return NULL;
}

static void on_load_more_clicked(GtkButton *btn G_GNUC_UNUSED, gpointer ud) {
    App *app = (App *)ud;
    ui_show_status(app, "⏳ Loading older messages...");

    LoadMoreCtx *ctx = malloc(sizeof(LoadMoreCtx));
    ctx->app = app;

    pthread_t tid;
    pthread_create(&tid, NULL, load_more_thread, ctx);
    pthread_detach(tid);
}

/* ═══════════════  Build UI  ═══════════════════════ */
void ui_build(App *app, GtkApplication *gtkapp) {
    /* Load CSS */
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_string(css, UM_CSS);
    gtk_style_context_add_provider_for_display(
        gdk_display_get_default(),
        GTK_STYLE_PROVIDER(css),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);

    /* Window */
    app->window = gtk_application_window_new(gtkapp);
    gtk_window_set_title(GTK_WINDOW(app->window), "UltraGMail");
    gtk_window_set_default_size(GTK_WINDOW(app->window), 1100, 700);

    /* Main vertical layout */
    GtkWidget *main_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_window_set_child(GTK_WINDOW(app->window), main_vbox);

    /* ── Header ── */
    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(header, "header-bar");

    GtkWidget *logo_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *title = gtk_label_new("⚡ ULTRAGMAIL");
    gtk_widget_add_css_class(title, "header-title");
    gtk_label_set_xalign(GTK_LABEL(title), 0);
    gtk_box_append(GTK_BOX(logo_box), title);

    GtkWidget *subtitle = gtk_label_new("v3.0 [ARCH] — Lazy Loading • MIME Decode");
    gtk_widget_add_css_class(subtitle, "header-subtitle");
    gtk_label_set_xalign(GTK_LABEL(subtitle), 0);
    gtk_box_append(GTK_BOX(logo_box), subtitle);

    gtk_box_append(GTK_BOX(header), logo_box);
    gtk_widget_set_hexpand(logo_box, TRUE);

    app->header_label = gtk_label_new("");
    gtk_widget_add_css_class(app->header_label, "header-subtitle");
    gtk_box_append(GTK_BOX(header), app->header_label);

    gtk_box_append(GTK_BOX(main_vbox), header);

    /* ── Body: sidebar + chat panel ── */
    GtkWidget *body = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_vexpand(body, TRUE);

    /* Sidebar */
    GtkWidget *sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(sidebar, "sidebar");
    gtk_widget_set_size_request(sidebar, 320, -1);

    GtkWidget *sidebar_hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(sidebar_hdr, "sidebar-header");
    GtkWidget *chats_lbl = gtk_label_new("💬 Chats");
    gtk_box_append(GTK_BOX(sidebar_hdr), chats_lbl);
    gtk_box_append(GTK_BOX(sidebar), sidebar_hdr);

    /* Scrollable chat list */
    GtkWidget *sb_scroll = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(sb_scroll, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sb_scroll),
        GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    /* Wrap listbox + load-more-btn in a vbox */
    GtkWidget *sb_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

    app->chat_listbox = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(app->chat_listbox), GTK_SELECTION_SINGLE);
    g_signal_connect(app->chat_listbox, "row-selected", G_CALLBACK(on_chat_selected), app);
    gtk_box_append(GTK_BOX(sb_vbox), app->chat_listbox);

    /* Load more button */
    app->load_more_btn = gtk_button_new_with_label("↑ Load older messages");
    gtk_widget_add_css_class(app->load_more_btn, "load-more-btn");
    gtk_widget_set_visible(app->load_more_btn, FALSE);
    g_signal_connect(app->load_more_btn, "clicked", G_CALLBACK(on_load_more_clicked), app);
    gtk_box_append(GTK_BOX(sb_vbox), app->load_more_btn);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sb_scroll), sb_vbox);
    gtk_box_append(GTK_BOX(sidebar), sb_scroll);

    gtk_box_append(GTK_BOX(body), sidebar);

    /* ── Right panel: stack (empty state / chat view) ── */
    app->stack = gtk_stack_new();
    gtk_widget_set_hexpand(app->stack, TRUE);

    /* Empty state page */
    GtkWidget *empty = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_add_css_class(empty, "empty-state");
    gtk_widget_set_halign(empty, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(empty, GTK_ALIGN_CENTER);

    GtkWidget *empty_icon = gtk_label_new("⚡");
    gtk_widget_add_css_class(empty_icon, "empty-icon");
    gtk_box_append(GTK_BOX(empty), empty_icon);

    GtkWidget *empty_txt = gtk_label_new("Select a chat to start messaging");
    gtk_widget_add_css_class(empty_txt, "empty-text");
    gtk_box_append(GTK_BOX(empty), empty_txt);

    gtk_stack_add_named(GTK_STACK(app->stack), empty, "empty");

    /* Chat view page */
    GtkWidget *chat_panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(chat_panel, "chat-panel");

    /* Chat header */
    GtkWidget *chat_hdr = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_add_css_class(chat_hdr, "chat-panel-header");

    app->contact_label = gtk_label_new("Contact");
    gtk_widget_add_css_class(app->contact_label, "contact-name-big");
    gtk_label_set_xalign(GTK_LABEL(app->contact_label), 0);
    gtk_box_append(GTK_BOX(chat_hdr), app->contact_label);

    gtk_box_append(GTK_BOX(chat_panel), chat_hdr);

    /* Loading indicator */
    app->loading_label = gtk_label_new("⏳ Loading messages...");
    gtk_widget_add_css_class(app->loading_label, "loading-indicator");
    gtk_widget_set_visible(app->loading_label, FALSE);
    gtk_box_append(GTK_BOX(chat_panel), app->loading_label);

    /* Scrollable message area */
    app->msg_area = gtk_scrolled_window_new();
    gtk_widget_set_vexpand(app->msg_area, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(app->msg_area),
        GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    app->msg_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(app->msg_box, "msg-area");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(app->msg_area), app->msg_box);
    gtk_box_append(GTK_BOX(chat_panel), app->msg_area);

    /* Input area wrapper */
    GtkWidget *input_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(input_vbox, "input-area");

    /* Subject field */
    app->subj_entry = gtk_entry_new();
    gtk_widget_add_css_class(app->subj_entry, "subj-field");
    gtk_entry_set_placeholder_text(GTK_ENTRY(app->subj_entry), "Subject (optional)");
    gtk_box_append(GTK_BOX(input_vbox), app->subj_entry);

    /* Bottom row: attach button + text field + send */
    GtkWidget *input_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(input_hbox, 8);

    app->attach_btn = gtk_button_new_with_label("📎");
    gtk_widget_add_css_class(app->attach_btn, "attach-button");
    g_signal_connect(app->attach_btn, "clicked", G_CALLBACK(on_attach_clicked), app);
    gtk_box_append(GTK_BOX(input_hbox), app->attach_btn);

    app->input_entry = gtk_entry_new();
    gtk_widget_add_css_class(app->input_entry, "input-field");
    gtk_entry_set_placeholder_text(GTK_ENTRY(app->input_entry), "Write a message... (Ctrl+V to attach image)");
    gtk_widget_set_hexpand(app->input_entry, TRUE);
    g_signal_connect(app->input_entry, "activate", G_CALLBACK(on_input_activate), app);
    gtk_box_append(GTK_BOX(input_hbox), app->input_entry);

    app->send_btn = gtk_button_new_with_label("Send ⚡");
    gtk_widget_add_css_class(app->send_btn, "send-button");
    g_signal_connect(app->send_btn, "clicked", G_CALLBACK(on_send_clicked), app);
    gtk_box_append(GTK_BOX(input_hbox), app->send_btn);

    gtk_box_append(GTK_BOX(input_vbox), input_hbox);

    app->attach_ready_lbl = gtk_label_new("📎 Image attached");
    gtk_widget_add_css_class(app->attach_ready_lbl, "attach-ready");
    gtk_widget_set_visible(app->attach_ready_lbl, FALSE);
    gtk_widget_set_halign(app->attach_ready_lbl, GTK_ALIGN_START);
    gtk_widget_set_margin_start(app->attach_ready_lbl, 8);
    gtk_widget_set_margin_bottom(app->attach_ready_lbl, 4);
    gtk_box_append(GTK_BOX(input_vbox), app->attach_ready_lbl);

    gtk_box_append(GTK_BOX(chat_panel), input_vbox);

    gtk_stack_add_named(GTK_STACK(app->stack), chat_panel, "chat");
    gtk_stack_set_visible_child_name(GTK_STACK(app->stack), "empty");
    
    /* Global Key Controller for Paste Attachment */
    GtkEventController *key_ctrl = gtk_event_controller_key_new();
    g_signal_connect(key_ctrl, "key-pressed", G_CALLBACK(on_key_pressed), app);
    gtk_widget_add_controller(app->window, key_ctrl);

    gtk_box_append(GTK_BOX(body), app->stack);
    gtk_box_append(GTK_BOX(main_vbox), body);

    /* ── Status bar ── */
    GtkWidget *status_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(status_bar, "status-bar");
    app->status_label = gtk_label_new("⚡ UltraGMail v3.0 ready — Ctrl+Q to quit");
    gtk_box_append(GTK_BOX(status_bar), app->status_label);
    gtk_box_append(GTK_BOX(main_vbox), status_bar);

    gtk_window_present(GTK_WINDOW(app->window));
}
