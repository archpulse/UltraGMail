/*
 * ╔══════════════════════════════════════════════════╗
 * ║  UltraGMail v3.0 — utils.c                       ║
 * ║  DynBuf, string utils, config, chat management   ║
 * ╚══════════════════════════════════════════════════╝
 */
#include "ultragmail.h"

/* ═══════════════════  DynBuf  ═══════════════════════ */
void dynbuf_init(DynBuf *b) {
    b->cap  = 4096;
    b->len  = 0;
    b->data = calloc(1, b->cap);
}

void dynbuf_free(DynBuf *b) {
    free(b->data);
    b->data = NULL;
    b->len = b->cap = 0;
}

size_t dynbuf_write(void *ptr, size_t sz, size_t nm, void *ud) {
    DynBuf *b = (DynBuf *)ud;
    size_t total = sz * nm;
    while (b->len + total + 1 > b->cap) {
        b->cap *= 2;
        b->data = realloc(b->data, b->cap);
    }
    memcpy(b->data + b->len, ptr, total);
    b->len += total;
    b->data[b->len] = '\0';
    return total;
}

/* ═══════════════════  String utils  ═════════════════ */
void str_trim(char *s) {
    char *end;
    while (isspace((unsigned char)*s)) memmove(s, s + 1, strlen(s));
    end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end)) *end-- = '\0';
}

char *str_dup(const char *s) {
    if (!s) return NULL;
    size_t n = strlen(s) + 1;
    char *d = malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}

/* Extract bare email from "Name <email@domain>" */
void extract_email(const char *hdr, char *out, size_t sz) {
    const char *lt = strchr(hdr, '<');
    const char *gt = strchr(hdr, '>');
    if (lt && gt && gt > lt) {
        size_t n = (size_t)(gt - lt - 1);
        if (n >= sz) n = sz - 1;
        memcpy(out, lt + 1, n);
        out[n] = '\0';
    } else {
        snprintf(out, sz, "%s", hdr);
    }
    str_trim(out);
}

/* Extract display name from "Name <email@domain>" */
void extract_name(const char *hdr, char *out, size_t sz) {
    const char *lt = strchr(hdr, '<');
    if (lt && lt > hdr) {
        size_t n = (size_t)(lt - hdr);
        if (n >= sz) n = sz - 1;
        memcpy(out, hdr, n);
        out[n] = '\0';
        str_trim(out);
        /* strip quotes */
        size_t len = strlen(out);
        if (len >= 2 && out[0] == '"' && out[len-1] == '"') {
            memmove(out, out + 1, len - 2);
            out[len - 2] = '\0';
        }
    } else {
        extract_email(hdr, out, sz);
    }
}

void time_short(time_t t, char *buf, size_t sz) {
    time_t now = time(NULL);
    struct tm tm_t, tm_now;
    localtime_r(&t, &tm_t);
    localtime_r(&now, &tm_now);
    if (tm_t.tm_year == tm_now.tm_year &&
        tm_t.tm_yday == tm_now.tm_yday) {
        strftime(buf, sz, "%H:%M", &tm_t);
    } else {
        strftime(buf, sz, "%d %b", &tm_t);
    }
}

/* ═══════════════════  Config  ═══════════════════════ */
int config_create_default(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    fprintf(f,
        "# UltraMail Configuration\n"
        "email=your.email@gmail.com\n"
        "password=your-app-password\n"
        "imap=imaps://imap.gmail.com:993\n"
        "smtp=smtps://smtp.gmail.com:465\n"
    );
    fclose(f);
    return 0;
}

int config_load(Account *a, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char line[UM_MAX_LINE];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = line, *val = eq + 1;
        str_trim(key);
        str_trim(val);
        char *nl = strchr(val, '\n');
        if (nl) *nl = '\0';

        if      (strcmp(key, "email")    == 0) snprintf(a->email,    sizeof(a->email),    "%s", val);
        else if (strcmp(key, "password") == 0) snprintf(a->password, sizeof(a->password), "%s", val);
        else if (strcmp(key, "imap")     == 0) snprintf(a->imap_url, sizeof(a->imap_url), "%s", val);
        else if (strcmp(key, "smtp")     == 0) snprintf(a->smtp_url, sizeof(a->smtp_url), "%s", val);
    }
    fclose(f);
    return 0;
}

/* ═══════════════════  Chat management  ═════════════ */
int chat_find_or_create(App *app, const char *email, const char *name) {
    for (int i = 0; i < app->chat_count; i++) {
        if (strcasecmp(app->chats[i].email, email) == 0)
            return i;
    }
    if (app->chat_count >= UM_MAX_CHATS) return -1;
    int idx = app->chat_count++;
    Chat *c = &app->chats[idx];
    memset(c, 0, sizeof(Chat));
    snprintf(c->email, sizeof(c->email), "%s", email);
    
    /* Жестко ставим Email как имя чата, игнорируя всё остальное */
    snprintf(c->display_name, sizeof(c->display_name), "%s", email); 
    
    return idx;
}

void chat_add_msg(App *app, int idx, Message *m) {
    if (idx < 0 || idx >= app->chat_count) { free(m->body); free(m); return; }
    Chat *c = &app->chats[idx];

    /* Duplicate check by UID */
    if (m->uid > 0) {
        Message *existing = c->head;
        while (existing) {
            if (existing->uid == m->uid) {
                /* Already have this message */
                free(m->body);
                free(m->img_data);
                free(m);
                return;
            }
            existing = existing->next;
        }
    }

    m->next = NULL;
    if (!c->head) {
        c->head = c->tail = m;
    } else {
        c->tail->next = m;
        c->tail = m;
    }
    c->count++;
    if (m->timestamp > c->last_time) {
        c->last_time = m->timestamp;
        /* Use subject as snippet for header-only messages */
        const char *snippet = (m->body && m->body[0]) ? m->body : m->subject;
        snprintf(c->last_snippet, sizeof(c->last_snippet), "%s", snippet);
        if (strlen(c->last_snippet) > 60)
            strcpy(c->last_snippet + 57, "...");
    }
    if (!m->read && !m->outgoing)
        c->unread++;
}

/* Find a message by UID within a chat */
Message *chat_find_msg_by_uid(App *app, int chat_idx, int uid) {
    if (chat_idx < 0 || chat_idx >= app->chat_count) return NULL;
    Message *m = app->chats[chat_idx].head;
    while (m) {
        if (m->uid == uid) return m;
        m = m->next;
    }
    return NULL;
}

/* Sort chats by most recent activity */
void chat_sort(App *app) {
    for (int i = 0; i < app->chat_count - 1; i++) {
        for (int j = 0; j < app->chat_count - i - 1; j++) {
            if (app->chats[j].last_time < app->chats[j+1].last_time) {
                Chat tmp = app->chats[j];
                app->chats[j] = app->chats[j+1];
                app->chats[j+1] = tmp;
            }
        }
    }
}

void chat_free_all(App *app) {
    for (int i = 0; i < app->chat_count; i++) {
        Message *m = app->chats[i].head;
        while (m) {
            Message *nxt = m->next;
            free(m->body);   /* free heap-allocated body */
            free(m->img_data);
            free(m);
            m = nxt;
        }
    }
    app->chat_count = 0;
    free(app->all_uids);
    app->all_uids = NULL;
    app->total_uids = 0;
}

/* ═══════════════  Pango Linkifier  ═════════════════ */
char *markup_links(const char *text) {
    if (!text) return g_strdup("");
    
    /* 1. Escape characters as required by Pango markup */
    gchar *escaped = g_markup_escape_text(text, -1);
    if (!escaped) return g_strdup("");

    GString *res = g_string_new("");
    const char *p = escaped;

    while (*p) {
        const char *u1 = strcasestr(p, "http://");
        const char *u2 = strcasestr(p, "https://");
        const char *url = NULL;

        if (u1 && u2) url = (u1 < u2) ? u1 : u2;
        else if (u1)  url = u1;
        else if (u2)  url = u2;

        if (!url) {
            g_string_append(res, p);
            break;
        }

        /* Append text before the URL */
        g_string_append_len(res, p, (size_t)(url - p));

        /* Detect end of URL */
        const char *end = url;
        while (*end && !isspace((unsigned char)*end) && *end != '<' && *end != '>') {
            end++;
        }

        /* Back-off trailing punctuation */
        size_t ulen = (size_t)(end - url);
        while (ulen > 0) {
            char last = url[ulen - 1];
            if (last == '.' || last == ',' || last == '!' || last == '?' || last == ')' || last == ';' || last == ':') {
                ulen--;
            } else break;
        }

        /* Append as <a> tag */
        g_string_append(res, "<a href=\"");
        g_string_append_len(res, url, ulen);
        g_string_append(res, "\">");
        g_string_append_len(res, url, ulen);
        g_string_append(res, "</a>");

        p = url + ulen;
    }

    g_free(escaped);
    return g_string_free(res, FALSE);
}
