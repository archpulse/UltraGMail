/*
 * ╔══════════════════════════════════════════════════╗
 * ║  UltraGMail v3.0 — Email-as-Messenger Client     ║
 * ║  Arch Linux • GTK4 • libcurl • Pure C            ║
 * ║  Lazy Loading • MIME/Base64 • SQLite3 • IDLE     ║
 * ╚══════════════════════════════════════════════════╝
 */
#ifndef ULTRAGMAIL_H
#define ULTRAGMAIL_H

#include <gtk/gtk.h>
#include <curl/curl.h>
#include <pthread.h>
#include <sqlite3.h>
#include <time.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include <strings.h>

#include <stdint.h>
#include "decode.h"

/* ── Limits ────────────────────────────────────────── */
#define UM_MAX_ADDR     256
#define UM_MAX_SUBJECT  512
#define UM_MAX_MSGID    512
#define UM_MAX_URL      512
#define UM_MAX_PASS     256
#define UM_MAX_CHATS    1024
#define UM_MAX_LINE     2048
#define UM_POLL_SEC     30
#define UM_PAGE_SIZE    50     /* messages per initial UltraGMail page */
#define UM_IDLE_TIMEOUT 25     /* IMAP IDLE re-issue interval (minutes) */

/* ── Message ───────────────────────────────────────── */
typedef struct Message {
    int     uid;            /* IMAP UID */
    char    from[UM_MAX_ADDR];
    char    to[UM_MAX_ADDR];
    char    subject[UM_MAX_SUBJECT];
    char   *body;           /* heap-allocated, NULL if not yet fetched */
    uint8_t *img_data;      /* heap-allocated binary image data */
    size_t  img_len;
    char    message_id[UM_MAX_MSGID];
    char    in_reply_to[UM_MAX_MSGID];
    time_t  timestamp;
    int     outgoing;       /* 1 = we sent it */
    int     read;
    int     body_loaded;    /* 0 = header-only, 1 = body fetched */
    int     flags;          /* IMAP flags bitmask */
    struct Message *next;
} Message;

/* ── Chat thread ───────────────────────────────────── */
typedef struct Chat {
    char     email[UM_MAX_ADDR];
    char     display_name[UM_MAX_ADDR];
    char     last_snippet[UM_MAX_SUBJECT];
    time_t   last_time;
    int      unread;
    int      count;
    Message *head;
    Message *tail;
} Chat;

/* ── Account credentials ───────────────────────────── */
typedef struct {
    char email[UM_MAX_ADDR];
    char password[UM_MAX_PASS];
    char imap_url[UM_MAX_URL];   /* imaps://imap.gmail.com:993 */
    char smtp_url[UM_MAX_URL];   /* smtps://smtp.gmail.com:465 */
} Account;

/* ── Curl dynamic buffer ──────────────────────────── */
typedef struct {
    char  *data;
    size_t len;
    size_t cap;
} DynBuf;

/* ── Application state ─────────────────────────────── */
typedef struct App {
    Account  account;
    Chat     chats[UM_MAX_CHATS];
    int      chat_count;
    int      selected;       /* active chat index, -1 = none */
    int      running;
    int      loading_body;   /* 1 = currently fetching a body */
    pthread_mutex_t mtx;

    /* ── SQLite3 ── */
    sqlite3 *db;
    char     db_path[1024];

    /* ── Lazy loading / pagination state ── */
    int     *all_uids;       /* all IMAP UIDs in INBOX (heap) */
    int      total_uids;     /* total UID count */
    int      fetched_header_count;
    int      oldest_uid_idx; /* index into all_uids of oldest fetched */

    /* GTK widgets */
    GtkWidget *window;
    GtkWidget *chat_listbox;
    GtkWidget *msg_area;
    GtkWidget *msg_box;
    GtkWidget *subj_entry;
    GtkWidget *attach_btn;
    GtkWidget *input_entry;
    GtkWidget *send_btn;
    GtkWidget *header_label;
    GtkWidget *status_label;
    GtkWidget *contact_label;
    GtkWidget *stack;
    GtkWidget *loading_label;
    GtkWidget *load_more_btn;
    GtkWidget *attach_ready_lbl;

    /* Attachment state */
    void     *attach_data;
    size_t    attach_size;
} App;

/* ── dynbuf ────────────────────────────────────────── */
void    dynbuf_init(DynBuf *b);
void    dynbuf_free(DynBuf *b);
size_t  dynbuf_write(void *ptr, size_t sz, size_t nm, void *ud);

/* ── config ────────────────────────────────────────── */
int     config_load(Account *a, const char *path);
int     config_create_default(const char *path);

/* ── db (SQLite3 persistence) ─────────────────────── */
#include "db.h"

/* ── network (IMAP/SMTP) ──────────────────────────── */
/*  Fetch UIDs newer than after_uid from INBOX.
 *  Passing after_uid=0 fetches all UIDs. */
int     imap_fetch_new_uids(App *app, int after_uid, int **out_uids, int *out_count);

/*  Fetch full header+body for a single UID. Saves to DB.
 *  Returns malloc'd decoded body (caller must free). */
char   *imap_fetch_single(App *app, int uid);

/*  Fetch BODY[TEXT] for a specific UID (on-demand body load).
 *  Returns malloc'd decoded text/plain body (caller must free). */
char   *imap_fetch_body(App *app, int uid, uint8_t **out_img_data, size_t *out_img_len);

/*  Block in IMAP IDLE until EXISTS/EXPUNGE is received or timeout.
 *  Returns the new EXISTS count, or -1 on error/timeout. */
int     imap_idle(App *app);

/*  Legacy (kept for load-more pagination). */
int     imap_fetch_uids(App *app);
int     imap_fetch_headers(App *app, int start_idx, int count);

int     smtp_send(App *app, const char *to, const char *subj, const char *body, const void *attach_data, size_t attach_size);

/* ── chat logic ────────────────────────────────────── */
int     chat_find_or_create(App *app, const char *email, const char *name);
void    chat_add_msg(App *app, int idx, Message *m);
void    chat_sort(App *app);
void    chat_free_all(App *app);
Message *chat_find_msg_by_uid(App *app, int chat_idx, int uid);

/* ── ui ────────────────────────────────────────────── */
void    ui_build(App *app, GtkApplication *gtkapp);
void    ui_refresh_chatlist(App *app);
void    ui_refresh_messages(App *app);
void    ui_show_status(App *app, const char *msg);
void    ui_show_loading(App *app, int show);

/* ── utils ─────────────────────────────────────────── */
void    str_trim(char *s);
void    extract_email(const char *hdr, char *out, size_t sz);
void    extract_name(const char *hdr, char *out, size_t sz);
void    time_short(time_t t, char *buf, size_t sz);
char   *str_dup(const char *s);
char   *markup_links(const char *text);

#endif
