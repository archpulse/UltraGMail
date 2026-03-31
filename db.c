/*
 * ╔══════════════════════════════════════════════════╗
 * ║  UltraGMail v3.0 — db.c                          ║
 * ║  SQLite3 local persistence layer                 ║
 * ╚══════════════════════════════════════════════════╝
 */
#include "ultragmail.h"
#include "db.h"
#include <string.h>

/* ═══════════════  Lifecycle  ═══════════════════════ */

int db_open(App *app, const char *path) {
    int rc = sqlite3_open(path, &app->db);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[db] Cannot open database: %s\n", sqlite3_errmsg(app->db));
        sqlite3_close(app->db);
        app->db = NULL;
        return -1;
    }
    /* Tune for performance: WAL mode + relaxed sync */
    sqlite3_exec(app->db, "PRAGMA journal_mode=WAL;", NULL, NULL, NULL);
    sqlite3_exec(app->db, "PRAGMA synchronous=NORMAL;", NULL, NULL, NULL);
    return 0;
}

void db_close(App *app) {
    if (app->db) {
        sqlite3_close(app->db);
        app->db = NULL;
    }
}

/* ═══════════════  Schema  ══════════════════════════ */

int db_init_schema(App *app) {
    if (!app->db) return -1;

    const char *sql =
        "CREATE TABLE IF NOT EXISTS messages ("
        "  uid          INTEGER PRIMARY KEY,"
        "  from_addr    TEXT NOT NULL,"
        "  to_addr      TEXT NOT NULL,"
        "  subject      TEXT,"
        "  body         TEXT,"           /* NULL until fetched on-demand */
        "  body_loaded  INTEGER DEFAULT 0,"
        "  message_id   TEXT,"
        "  in_reply_to  TEXT,"
        "  timestamp    INTEGER,"
        "  outgoing     INTEGER DEFAULT 0,"
        "  read_flag    INTEGER DEFAULT 1"
        ");"
        "CREATE INDEX IF NOT EXISTS idx_timestamp ON messages(timestamp);"
        "CREATE INDEX IF NOT EXISTS idx_from ON messages(from_addr);";

    char *err = NULL;
    int rc = sqlite3_exec(app->db, sql, NULL, NULL, &err);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[db] Schema error: %s\n", err);
        sqlite3_free(err);
        return -1;
    }

    /* Upgrade existing schemas smoothly */
    sqlite3_exec(app->db, "ALTER TABLE messages ADD COLUMN img_data BLOB;", NULL, NULL, NULL);
    sqlite3_exec(app->db, "ALTER TABLE messages ADD COLUMN img_len INTEGER;", NULL, NULL, NULL);

    return 0;
}

/* ═══════════════  Read  ════════════════════════════ */

int db_load_all(App *app) {
    if (!app->db) return -1;

    const char *sql =
        "SELECT uid, from_addr, to_addr, subject, body, body_loaded,"
        "       message_id, in_reply_to, timestamp, outgoing, read_flag,"
        "       img_data, img_len"
        " FROM messages ORDER BY timestamp ASC;";

    sqlite3_stmt *stmt = NULL;
    int rc = sqlite3_prepare_v2(app->db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[db] Load prepare error: %s\n", sqlite3_errmsg(app->db));
        return -1;
    }

    int loaded = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Message *m = calloc(1, sizeof(Message));
        if (!m) continue;

        m->uid        = sqlite3_column_int(stmt, 0);
        const char *from_addr = (const char *)sqlite3_column_text(stmt, 1);
        const char *to_addr   = (const char *)sqlite3_column_text(stmt, 2);
        const char *subject   = (const char *)sqlite3_column_text(stmt, 3);
        const char *body      = (const char *)sqlite3_column_text(stmt, 4);
        m->body_loaded        = sqlite3_column_int(stmt, 5);
        const char *msgid     = (const char *)sqlite3_column_text(stmt, 6);
        const char *inrepto   = (const char *)sqlite3_column_text(stmt, 7);
        m->timestamp          = (time_t)sqlite3_column_int64(stmt, 8);
        m->outgoing           = sqlite3_column_int(stmt, 9);
        m->read               = sqlite3_column_int(stmt, 10);

        int img_len = sqlite3_column_int(stmt, 12);
        if (img_len > 0) {
            const void *blob = sqlite3_column_blob(stmt, 11);
            if (blob) {
                m->img_data = malloc(img_len);
                memcpy(m->img_data, blob, img_len);
                m->img_len = img_len;
            }
        }

        if (from_addr) snprintf(m->from,       sizeof(m->from),       "%s", from_addr);
        if (to_addr)   snprintf(m->to,         sizeof(m->to),         "%s", to_addr);
        if (subject)   snprintf(m->subject,    sizeof(m->subject),    "%s", subject);
        if (msgid)     snprintf(m->message_id, sizeof(m->message_id), "%s", msgid);
        if (inrepto)   snprintf(m->in_reply_to,sizeof(m->in_reply_to),"%s", inrepto);

        /* Body is heap-allocated (may be NULL for header-only messages) */
        m->body = body ? strdup(body) : NULL;

        /* Determine contact for this message */
        char contact_email[UM_MAX_ADDR], contact_name[UM_MAX_ADDR];
        if (m->outgoing) {
            extract_email(m->to, contact_email, sizeof(contact_email));
            extract_name(m->to, contact_name, sizeof(contact_name));
        } else {
            extract_email(m->from, contact_email, sizeof(contact_email));
            extract_name(m->from, contact_name, sizeof(contact_name));
        }

        /* Skip Google notifications */
        if (strcasestr(m->from, "google") ||
            strcasestr(m->from, "noreply") ||
            strcasestr(m->from, "no-reply")) {
            free(m->body);
            free(m);
            continue;
        }

        pthread_mutex_lock(&app->mtx);
        int ci = chat_find_or_create(app, contact_email, contact_name);
        if (ci >= 0) chat_add_msg(app, ci, m);
        else { free(m->body); free(m); }
        pthread_mutex_unlock(&app->mtx);

        loaded++;
    }

    sqlite3_finalize(stmt);

    pthread_mutex_lock(&app->mtx);
    chat_sort(app);
    pthread_mutex_unlock(&app->mtx);

    return loaded;
}

int db_get_max_uid(App *app) {
    if (!app->db) return 0;

    const char *sql = "SELECT COALESCE(MAX(uid), 0) FROM messages;";
    sqlite3_stmt *stmt = NULL;
    int rc = sqlite3_prepare_v2(app->db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) return 0;

    int max_uid = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        max_uid = sqlite3_column_int(stmt, 0);

    sqlite3_finalize(stmt);
    return max_uid;
}

/* ═══════════════  Write  ═══════════════════════════ */

int db_save_message(App *app, const Message *m) {
    if (!app->db || !m) return -1;

    const char *sql =
        "INSERT OR IGNORE INTO messages"
        " (uid, from_addr, to_addr, subject, body, body_loaded,"
        "  message_id, in_reply_to, timestamp, outgoing, read_flag,"
        "  img_data, img_len)"
        " VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?);";

    sqlite3_stmt *stmt = NULL;
    int rc = sqlite3_prepare_v2(app->db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[db] Save prepare error: %s\n", sqlite3_errmsg(app->db));
        return -1;
    }

    sqlite3_bind_int(stmt,  1, m->uid);
    sqlite3_bind_text(stmt, 2, m->from,        -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, m->to,          -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 4, m->subject,     -1, SQLITE_STATIC);
    if (m->body)
        sqlite3_bind_text(stmt, 5, m->body,    -1, SQLITE_STATIC);
    else
        sqlite3_bind_null(stmt, 5);
    sqlite3_bind_int(stmt,  6, m->body_loaded);
    sqlite3_bind_text(stmt, 7, m->message_id,  -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 8, m->in_reply_to, -1, SQLITE_STATIC);
    sqlite3_bind_int64(stmt,9, (sqlite3_int64)m->timestamp);
    sqlite3_bind_int(stmt, 10, m->outgoing);
    sqlite3_bind_int(stmt, 11, m->read);

    if (m->img_data && m->img_len > 0) {
        sqlite3_bind_blob(stmt, 12, m->img_data, m->img_len, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 13, m->img_len);
    } else {
        sqlite3_bind_null(stmt, 12);
        sqlite3_bind_int(stmt, 13, 0);
    }

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return (rc == SQLITE_DONE) ? 0 : -1;
}

int db_update_body(App *app, int uid, const char *body, const uint8_t *img_data, size_t img_len) {
    if (!app->db || !body) return -1;

    const char *sql =
        "UPDATE messages SET body=?, body_loaded=1, img_data=?, img_len=? WHERE uid=?;";

    sqlite3_stmt *stmt = NULL;
    int rc = sqlite3_prepare_v2(app->db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) return -1;

    sqlite3_bind_text(stmt, 1, body, -1, SQLITE_STATIC);
    if (img_data && img_len > 0) {
        sqlite3_bind_blob(stmt, 2, img_data, img_len, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 3, img_len);
    } else {
        sqlite3_bind_null(stmt, 2);
        sqlite3_bind_int(stmt, 3, 0);
    }
    sqlite3_bind_int(stmt, 4, uid);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return (rc == SQLITE_DONE) ? 0 : -1;
}
