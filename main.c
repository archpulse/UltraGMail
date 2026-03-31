/*
 * ╔══════════════════════════════════════════════════╗
 * ║  UltraGMail v3.0 — main.c                        ║
 * ║  SQLite startup load + IMAP IDLE real-time poll  ║
 * ╚══════════════════════════════════════════════════╝
 */
#include "ultragmail.h"
#include <unistd.h>
#include <sys/stat.h>

static App g_app;

/* ─────────────────────────────────────────────────── */
/* Idle thread: blocks in IMAP IDLE, wakes on EXISTS  */
/* ─────────────────────────────────────────────────── */
static void *idle_thread(void *arg) {
    App *app = (App *)arg;

    while (app->running) {
        /*
         * Block inside imap_idle().
         * Returns -1 on timeout/error (re-enter IDLE).
         * Returns new EXISTS count on new mail arrival.
         */
        int result = imap_idle(app);

        if (!app->running) break;

        if (result > 0) {
            /* New mail arrived — find the max local UID */
            int last_uid = db_get_max_uid(app);

            /* Fetch all UIDs newer than what we have */
            int *new_uids = NULL;
            int  new_count = 0;
            imap_fetch_new_uids(app, last_uid, &new_uids, &new_count);

            if (new_count > 0) {
                for (int i = 0; i < new_count && app->running; i++) {
                    imap_fetch_single(app, new_uids[i]);
                }
                free(new_uids);

                pthread_mutex_lock(&app->mtx);
                chat_sort(app);
                pthread_mutex_unlock(&app->mtx);

                /* Notify UI from GTK main thread */
                g_idle_add_once(
                    (GSourceOnceFunc)(void(*)(void))ui_refresh_chatlist, app);

                if (app->selected >= 0)
                    g_idle_add_once(
                        (GSourceOnceFunc)(void(*)(void))ui_refresh_messages, app);
            } else {
                free(new_uids);
            }
        } else {
            /* Prevent CPU spin on network error or immediate drops */
            sleep(5);
        }
    }
    return NULL;
}

/* ─────────────────────────────────────────────────── */
/* Startup thread: load DB → fetch only new from IMAP  */
/* ─────────────────────────────────────────────────── */
static void *startup_thread(void *arg) {
    App *app = (App *)arg;

    /* ① Instantly load everything from SQLite */
    int local_count = db_load_all(app);

    /* Show chats right away from local cache */
    g_idle_add_once(
        (GSourceOnceFunc)(void(*)(void))ui_refresh_chatlist, app);

    char status_msg[128];
    snprintf(status_msg, sizeof(status_msg),
             "⚡ Loaded %d messages from cache — checking IMAP...", local_count);
    /* ui_show_status is GTK-safe only from main thread, use g_idle_add */
    /* We'll update status through the idle mechanism */

    /* ② Find the highest UID we already have */
    int last_uid = db_get_max_uid(app);

    /* ③ Fetch only UIDs newer than last_uid (or last 50 if fresh) */
    int *new_uids  = NULL;
    int  new_count = 0;

    imap_fetch_new_uids(app, last_uid, &new_uids, &new_count);

    if (new_count > 0) {
        /* Fetch full messages; each call saves to SQLite + adds to chat */
        for (int i = 0; i < new_count && app->running; i++)
            imap_fetch_single(app, new_uids[i]);
        free(new_uids);

        pthread_mutex_lock(&app->mtx);
        chat_sort(app);
        pthread_mutex_unlock(&app->mtx);

        g_idle_add_once(
            (GSourceOnceFunc)(void(*)(void))ui_refresh_chatlist, app);
    } else {
        free(new_uids);
    }

    /* ④ If this is the very first run (empty DB), seed with last 50 */
    if (last_uid == 0) {
        int uid_count = imap_fetch_uids(app);
        if (uid_count > 0) {
            int start = uid_count > UM_PAGE_SIZE ? uid_count - UM_PAGE_SIZE : 0;
            imap_fetch_headers(app, start, UM_PAGE_SIZE);

            g_idle_add_once(
                (GSourceOnceFunc)(void(*)(void))ui_refresh_chatlist, app);
        }
    }

    /* ⑤ Switch to IDLE mode for real-time updates */
    if (app->running) {
        pthread_t tid;
        pthread_create(&tid, NULL, idle_thread, app);
        pthread_detach(tid);
    }

    return NULL;
}

/* ─────────────────────────────────────────────────── */
/* GTK activate                                        */
/* ─────────────────────────────────────────────────── */
static void on_activate(GtkApplication *gtkapp, gpointer ud) {
    App *app = (App *)ud;

    ui_build(app, gtkapp);

    const char *home = getenv("HOME");

    /* Config setup */
    char config_dir[1024];
    snprintf(config_dir, sizeof(config_dir), "%s/.config/ultragmail", home);
    mkdir(config_dir, 0700);

    char config_path[1024];
    snprintf(config_path, sizeof(config_path), "%s/config", config_dir);

    if (config_load(&app->account, config_path) != 0) {
        config_create_default(config_path);
        char msg[1024];
        snprintf(msg, sizeof(msg),
            "⚠ Config created at %s — edit it with your credentials", config_path);
        ui_show_status(app, msg);
        return;
    }

    if (strcmp(app->account.email, "your.email@gmail.com") == 0) {
        ui_show_status(app, "⚠ Edit ~/.config/ultragmail/config with your credentials");
        return;
    }

    /* Open SQLite database */
    snprintf(app->db_path, sizeof(app->db_path), "%s/messages.db", config_dir);
    if (db_open(app, app->db_path) != 0) {
        ui_show_status(app, "✗ Failed to open local database");
        return;
    }
    db_init_schema(app);

    ui_show_status(app, "⚡ Loading messages from local cache...");

    app->running = 1;
    pthread_t tid;
    pthread_create(&tid, NULL, startup_thread, app);
    pthread_detach(tid);
}

/* ─────────────────────────────────────────────────── */
/* GTK shutdown                                        */
/* ─────────────────────────────────────────────────── */
static void on_shutdown(GtkApplication *gtkapp G_GNUC_UNUSED, gpointer ud) {
    App *app = (App *)ud;
    app->running = 0;
    chat_free_all(app);
    db_close(app);
    pthread_mutex_destroy(&app->mtx);
    curl_global_cleanup();
}

/* ═══════════════  MAIN  ═══════════════════════════ */
int main(int argc, char *argv[]) {
    memset(&g_app, 0, sizeof(App));
    g_app.selected = -1;
    pthread_mutex_init(&g_app.mtx, NULL);
    curl_global_init(CURL_GLOBAL_ALL);

    GtkApplication *gtkapp = gtk_application_new(
        "dev.ultragmail.app",
        G_APPLICATION_DEFAULT_FLAGS);

    g_signal_connect(gtkapp, "activate", G_CALLBACK(on_activate), &g_app);
    g_signal_connect(gtkapp, "shutdown", G_CALLBACK(on_shutdown), &g_app);

    int status = g_application_run(G_APPLICATION(gtkapp), argc, argv);
    g_object_unref(gtkapp);
    return status;
}
