/*
 * ╔══════════════════════════════════════════════════╗
 * ║  UltraGMail v3.0 — db.h                          ║
 * ║  SQLite3 local persistence layer                 ║
 * ╚══════════════════════════════════════════════════╝
 */
#ifndef DB_H
#define DB_H

#include <sqlite3.h>
#include <time.h>

/* Forward-declare App to avoid circular include */
struct App;

/* ── Lifecycle ─────────────────────────────────────── */
/*  Open (or create) the messages database.
 *  Returns 0 on success, -1 on failure. */
int  db_open(struct App *app, const char *path);

/*  Close the database handle cleanly. */
void db_close(struct App *app);

/* ── Schema ────────────────────────────────────────── */
/*  Create tables if they don't exist yet. */
int  db_init_schema(struct App *app);

/* ── Read ──────────────────────────────────────────── */
/*  Load all persisted messages into the in-memory chat list.
 *  Called once at startup before any IMAP fetch. */
int  db_load_all(struct App *app);

/*  Return the highest UID stored locally, or 0 if none. */
int  db_get_max_uid(struct App *app);

/* ── Write ─────────────────────────────────────────── */
/*  Persist a single Message to the DB.
 *  Ignores duplicates (INSERT OR IGNORE). */
int  db_save_message(struct App *app, const struct Message *m);

/*  Update the body column for a given UID. */
int  db_update_body(struct App *app, int uid, const char *body, const uint8_t *img_data, size_t img_len);

#endif
