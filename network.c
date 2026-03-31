/*
 * ╔══════════════════════════════════════════════════╗
 * ║  UltraGMail v3.0 — network.c                     ║
 * ║  IMAP IDLE • selective UID fetch • SMTP send     ║
 * ╚══════════════════════════════════════════════════╝
 */
#define _XOPEN_SOURCE 700
#include "ultragmail.h"
#include <sys/socket.h>
#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

/* ─────────────────────────────────────────────────── */
/* Internal URL buffer size                            */
#define UM_URL_BUF 1024

/* ═══════════════  Header parser  ═══════════════════ */

static void parse_header(const char *raw, const char *name, char *out, size_t sz) {
    out[0] = '\0';
    char needle[128];
    snprintf(needle, sizeof(needle), "\r\n%s: ", name);
    const char *p = strstr(raw, needle);
    if (!p) {
        snprintf(needle, sizeof(needle), "%s: ", name);
        if (strncasecmp(raw, needle, strlen(needle)) == 0)
            p = raw - 2;
        else return;
    }
    p = strchr(p + 2, ':');
    if (!p) return;
    p++;
    while (*p == ' ') p++;
    const char *end = strstr(p, "\r\n");
    if (!end) end = p + strlen(p);
    size_t n = (size_t)(end - p);
    if (n >= sz) n = sz - 1;
    memcpy(out, p, n);
    out[n] = '\0';
}

/* Parse INTERNALDATE */
static time_t parse_imap_date(const char *s) {
    struct tm tm = {0};
    if (strptime(s, "%d-%b-%Y %H:%M:%S", &tm)) return mktime(&tm);
    if (strptime(s, "%a, %d %b %Y %H:%M:%S", &tm)) return mktime(&tm);
    return time(NULL);
}

/* ═══════════════  CURL helper  ════════════════════ */

static CURL *make_imap_curl(App *app, DynBuf *buf, const char *url) {
    CURL *curl = curl_easy_init();
    if (!curl) return NULL;
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_USERNAME, app->account.email);
    curl_easy_setopt(curl, CURLOPT_PASSWORD, app->account.password);
    curl_easy_setopt(curl, CURLOPT_USE_SSL, (long)CURLUSESSL_ALL);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, dynbuf_write);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, buf);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_VERBOSE, 0L);
    return curl;
}

/* ═══════════════  Parse raw IMAP data into Message  ═ */

static Message *parse_raw_email(App *app, const char *raw, int uid) {
    char from_hdr[UM_MAX_ADDR] = {0};
    parse_header(raw, "From", from_hdr, sizeof(from_hdr));

    /* Filter Google/noreply noise */
    if (strcasestr(from_hdr, "google") ||
        strcasestr(from_hdr, "noreply") ||
        strcasestr(from_hdr, "no-reply"))
        return NULL;

    Message *m = calloc(1, sizeof(Message));
    if (!m) return NULL;

    m->uid = uid;
    snprintf(m->from, sizeof(m->from), "%s", from_hdr);
    decode_rfc2047(m->from);
    parse_header(raw, "To",          m->to,         sizeof(m->to));
    decode_rfc2047(m->to);
    parse_header(raw, "Subject",     m->subject,    sizeof(m->subject));
    decode_rfc2047(m->subject);
    parse_header(raw, "Message-ID",  m->message_id, sizeof(m->message_id));
    parse_header(raw, "In-Reply-To", m->in_reply_to,sizeof(m->in_reply_to));

    char date_hdr[128] = {0};
    parse_header(raw, "Date", date_hdr, sizeof(date_hdr));
    m->timestamp = parse_imap_date(date_hdr);
    m->read = 1;

    char sender_email[UM_MAX_ADDR];
    extract_email(from_hdr, sender_email, sizeof(sender_email));
    m->outgoing = (strcasecmp(sender_email, app->account.email) == 0);

    return m;
}

/* ═══════════════  STEP 1: Fetch new UIDs  ══════════ */

int imap_fetch_new_uids(App *app, int after_uid, int **out_uids, int *out_count) {
    char url[UM_URL_BUF];
    snprintf(url, sizeof(url), "%s/INBOX", app->account.imap_url);

    DynBuf buf;
    dynbuf_init(&buf);

    CURL *curl = make_imap_curl(app, &buf, url);
    if (!curl) { dynbuf_free(&buf); return -1; }

    /* UID SEARCH UID <n>:* to get only new ones, or ALL for fresh start */
    char cmd[128];
    if (after_uid > 0)
        snprintf(cmd, sizeof(cmd), "UID SEARCH UID %d:*", after_uid + 1);
    else
        snprintf(cmd, sizeof(cmd), "UID SEARCH ALL");

    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, cmd);
    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) { dynbuf_free(&buf); return -1; }

    int *uids = malloc(sizeof(int) * 16384);
    int count = 0;
    const char *p = buf.data;
    while (p && *p) {
        while (*p && !isdigit((unsigned char)*p)) p++;
        if (!*p) break;
        int num = atoi(p);
        if (num > after_uid && count < 16384) uids[count++] = num;
        while (*p && isdigit((unsigned char)*p)) p++;
    }
    dynbuf_free(&buf);

    *out_uids  = uids;
    *out_count = count;
    return count;
}

/* ═══════════════  STEP 2: Full header fetch for one UID  ═ */

char *imap_fetch_single(App *app, int uid) {
    /* Fetch the full message (headers + body in one request) */
    char url[UM_URL_BUF];
    snprintf(url, sizeof(url), "%s/INBOX/;UID=%d", app->account.imap_url, uid);

    DynBuf mbuf;
    dynbuf_init(&mbuf);

    CURL *curl = make_imap_curl(app, &mbuf, url);
    if (!curl) { dynbuf_free(&mbuf); return NULL; }

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) { dynbuf_free(&mbuf); return NULL; }

    /* Parse header fields into a Message struct */
    Message *m = parse_raw_email(app, mbuf.data, uid);
    if (!m) { dynbuf_free(&mbuf); return NULL; }

    /* Decode body now */
    char *body = NULL;
    uint8_t *img_data = NULL;
    size_t img_len = 0;
    mime_extract_parts(mbuf.data, mbuf.len, &body, &img_data, &img_len);
    dynbuf_free(&mbuf);

    if (!body) body = strdup("[No text content]");

    m->body        = body;
    m->img_data    = img_data;
    m->img_len     = img_len;
    m->body_loaded = 1;

    /* Insert into chat list */
    char contact_email[UM_MAX_ADDR], contact_name[UM_MAX_ADDR];
    if (m->outgoing) {
        extract_email(m->to, contact_email, sizeof(contact_email));
        extract_name(m->to, contact_name, sizeof(contact_name));
    } else {
        extract_email(m->from, contact_email, sizeof(contact_email));
        extract_name(m->from, contact_name, sizeof(contact_name));
    }

    pthread_mutex_lock(&app->mtx);
    int ci = chat_find_or_create(app, contact_email, contact_name);
    if (ci >= 0) chat_add_msg(app, ci, m);
    else { free(m->body); free(m); m = NULL; }
    pthread_mutex_unlock(&app->mtx);

    /* Persist to SQLite */
    if (m) {
        db_save_message(app, m);
        return strdup(m->body ? m->body : "");
    }
    return NULL;
}

/* ═══════════════  On-Demand Body Fetch  ════════════ */

char *imap_fetch_body(App *app, int uid, uint8_t **out_img_data, size_t *out_img_len) {
    char url[UM_URL_BUF];
    snprintf(url, sizeof(url), "%s/INBOX/;UID=%d", app->account.imap_url, uid);

    DynBuf mbuf;
    dynbuf_init(&mbuf);

    CURL *curl = make_imap_curl(app, &mbuf, url);
    if (!curl) { dynbuf_free(&mbuf); return NULL; }

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) { dynbuf_free(&mbuf); return NULL; }

    char *body = NULL;
    mime_extract_parts(mbuf.data, mbuf.len, &body, out_img_data, out_img_len);
    dynbuf_free(&mbuf);

    if (!body) body = strdup("[No text content]");

    /* Persist the decoded body to SQLite */
    db_update_body(app, uid, body, out_img_data ? *out_img_data : NULL, out_img_len ? *out_img_len : 0);

    return body;
}

/* ═══════════════  Legacy helpers (for pagination)  ═ */

int imap_fetch_uids(App *app) {
    int *uids = NULL;
    int count = 0;
    if (imap_fetch_new_uids(app, 0, &uids, &count) < 0) return -1;

    pthread_mutex_lock(&app->mtx);
    free(app->all_uids);
    app->all_uids   = uids;
    app->total_uids = count;
    pthread_mutex_unlock(&app->mtx);
    return count;
}

int imap_fetch_headers(App *app, int start_idx, int count) {
    if (!app->all_uids || app->total_uids == 0) return 0;
    if (start_idx < 0) start_idx = 0;
    int end_idx = start_idx + count;
    if (end_idx > app->total_uids) end_idx = app->total_uids;

    int fetched = 0;
    for (int i = start_idx; i < end_idx; i++) {
        int uid = app->all_uids[i];

        /* Skip if already in memory */
        pthread_mutex_lock(&app->mtx);
        int already = 0;
        for (int c = 0; c < app->chat_count && !already; c++) {
            for (Message *m = app->chats[c].head; m; m = m->next)
                if (m->uid == uid) { already = 1; break; }
        }
        pthread_mutex_unlock(&app->mtx);
        if (already) continue;

        char url[UM_URL_BUF];
        snprintf(url, sizeof(url), "%s/INBOX/;UID=%d/;SECTION=HEADER",
                 app->account.imap_url, uid);

        DynBuf mbuf;
        dynbuf_init(&mbuf);
        CURL *curl = make_imap_curl(app, &mbuf, url);
        if (!curl) { dynbuf_free(&mbuf); continue; }

        CURLcode res = curl_easy_perform(curl);
        curl_easy_cleanup(curl);
        if (res != CURLE_OK) { dynbuf_free(&mbuf); continue; }

        Message *m = parse_raw_email(app, mbuf.data, uid);
        dynbuf_free(&mbuf);
        if (!m) continue;

        m->body_loaded = 0;
        m->body        = NULL;

        char contact_email[UM_MAX_ADDR], contact_name[UM_MAX_ADDR];
        if (m->outgoing) {
            extract_email(m->to, contact_email, sizeof(contact_email));
            extract_name(m->to, contact_name, sizeof(contact_name));
        } else {
            extract_email(m->from, contact_email, sizeof(contact_email));
            extract_name(m->from, contact_name, sizeof(contact_name));
        }

        pthread_mutex_lock(&app->mtx);
        int ci = chat_find_or_create(app, contact_email, contact_name);
        if (ci >= 0) chat_add_msg(app, ci, m);
        else { free(m); }
        pthread_mutex_unlock(&app->mtx);

        db_save_message(app, m);
        fetched++;
    }

    pthread_mutex_lock(&app->mtx);
    app->fetched_header_count += fetched;
    app->oldest_uid_idx = start_idx;
    chat_sort(app);
    pthread_mutex_unlock(&app->mtx);

    return fetched;
}

/* ═══════════════  IMAP IDLE (raw TLS socket)  ══════ */
/*
 * libcurl doesn't natively support IMAP IDLE (it's a long-running
 * command that requires reading server push data while blocked).
 * We implement it with a small raw TLS/TCP connection using OpenSSL,
 * mirroring exactly what libcurl would configure for imaps://.
 *
 * Protocol flow:
 *   C: A001 LOGIN user pass\r\n
 *   S: * OK / A001 OK LOGIN
 *   C: A002 SELECT INBOX\r\n
 *   S: * EXISTS n  (current count)
 *   C: A003 IDLE\r\n
 *   S: + idling
 *   --- BLOCK here until server sends "* N EXISTS" or timeout ---
 *   C: DONE\r\n
 *   C: A004 LOGOUT\r\n
 */

/* Parse host + port from imaps://host:port */
static int parse_imap_url(const char *imap_url, char *host, size_t hsz, int *port) {
    /* imap_url looks like: imaps://imap.gmail.com:993 */
    const char *p = strstr(imap_url, "://");
    if (!p) return -1;
    p += 3;
    const char *colon = strrchr(p, ':');
    if (!colon) return -1;
    size_t hlen = (size_t)(colon - p);
    if (hlen >= hsz) hlen = hsz - 1;
    memcpy(host, p, hlen);
    host[hlen] = '\0';
    *port = atoi(colon + 1);
    return 0;
}

/* Send a full line to the TLS socket */
static int tls_send(SSL *ssl, const char *line) {
    size_t len = strlen(line);
    size_t sent = 0;
    while (sent < len) {
        int n = SSL_write(ssl, line + sent, (int)(len - sent));
        if (n <= 0) return -1;
        sent += (size_t)n;
    }
    return 0;
}

/* Read from TLS socket into a buffer until \n is seen or buf full */
static int tls_readline(SSL *ssl, char *buf, size_t sz) {
    size_t pos = 0;
    while (pos < sz - 1) {
        int n = SSL_read(ssl, buf + pos, 1);
        if (n <= 0) return -1;
        if (buf[pos] == '\n') { pos++; break; }
        pos++;
    }
    buf[pos] = '\0';
    return (int)pos;
}

int imap_idle(App *app) {
    char host[256];
    int  port = 993;
    if (parse_imap_url(app->account.imap_url, host, sizeof(host), &port) < 0)
        return -1;

    /* ── TCP connect ── */
    struct addrinfo hints = {0}, *res = NULL;
    hints.ai_family   = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    char port_str[16];
    snprintf(port_str, sizeof(port_str), "%d", port);
    if (getaddrinfo(host, port_str, &hints, &res) != 0) return -1;

    int sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (sock < 0) { freeaddrinfo(res); return -1; }
    if (connect(sock, res->ai_addr, res->ai_addrlen) < 0) {
        close(sock); freeaddrinfo(res); return -1;
    }
    freeaddrinfo(res);

    /* ── TLS handshake ── */
    SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) { close(sock); return -1; }
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, NULL);
    SSL_CTX_set_default_verify_paths(ctx);

    SSL *ssl = SSL_new(ctx);
    SSL_set_fd(ssl, sock);
    SSL_set_tlsext_host_name(ssl, host);
    if (SSL_connect(ssl) != 1) {
        SSL_free(ssl); SSL_CTX_free(ctx); close(sock); return -1;
    }

    char line[4096];
    /* Read server greeting */
    tls_readline(ssl, line, sizeof(line));

    /* LOGIN */
    char cmd[UM_MAX_ADDR + UM_MAX_PASS + 64];
    snprintf(cmd, sizeof(cmd), "A001 LOGIN %s %s\r\n",
             app->account.email, app->account.password);
    tls_send(ssl, cmd);
    /* Drain login response */
    do { tls_readline(ssl, line, sizeof(line)); }
    while (line[0] == '*' || strncmp(line, "A001", 4) != 0);

    /* SELECT INBOX */
    tls_send(ssl, "A002 SELECT INBOX\r\n");
    int server_exists = 0;
    do {
        tls_readline(ssl, line, sizeof(line));
        /* Parse "* N EXISTS" */
        if (line[0] == '*') {
            int n = 0;
            if (sscanf(line, "* %d EXISTS", &n) == 1)
                server_exists = n;
        }
    } while (strncmp(line, "A002", 4) != 0);

    /* Send IDLE */
    tls_send(ssl, "A003 IDLE\r\n");
    /* Read continuation "+ idling" */
    tls_readline(ssl, line, sizeof(line));

    /*
     * Set a read timeout of UM_IDLE_TIMEOUT minutes.
     * RFC 2177 recommends re-issuing IDLE every 29 minutes.
     */
    struct timeval tv;
    tv.tv_sec  = UM_IDLE_TIMEOUT * 60;
    tv.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    int new_exists = server_exists;
    int got_new    = 0;

    /* Block waiting for server push */
    while (app->running) {
        int n = tls_readline(ssl, line, sizeof(line));
        if (n <= 0) break;   /* timeout or error — re-enter IDLE */

        int cnt = 0;
        if (sscanf(line, "* %d EXISTS", &cnt) == 1 && cnt > server_exists) {
            new_exists = cnt;
            got_new    = 1;
            break;
        }
    }

    /* Send DONE to terminate IDLE */
    tls_send(ssl, "DONE\r\n");
    /* Drain IDLE completion */
    do { tls_readline(ssl, line, sizeof(line)); }
    while (strncmp(line, "A003", 4) != 0);

    /* LOGOUT */
    tls_send(ssl, "A004 LOGOUT\r\n");

    SSL_shutdown(ssl);
    SSL_free(ssl);
    SSL_CTX_free(ctx);
    close(sock);

    return got_new ? new_exists : -1;
}

/* ═══════════════  SMTP SEND  ═══════════════════════ */

struct UploadCtx { const char *data; size_t len; size_t pos; };

static size_t smtp_read_cb(char *ptr, size_t sz, size_t nm, void *ud) {
    struct UploadCtx *uc = (struct UploadCtx *)ud;
    size_t max  = sz * nm;
    size_t left = uc->len - uc->pos;
    if (left == 0) return 0;
    size_t n = left < max ? left : max;
    memcpy(ptr, uc->data + uc->pos, n);
    uc->pos += n;
    return n;
}

int smtp_send(App *app, const char *to, const char *subj, const char *body, const void *attach_data, size_t attach_size) {
    CURL *curl = curl_easy_init();
    if (!curl) return -1;

    char *msg_data = NULL;
    size_t msg_len = 0;

    if (attach_data && attach_size > 0) {
        char *b64 = g_base64_encode(attach_data, attach_size);
        const char *boundary = "----UltraGMailBoundary123456789";
        
        /* Estimate msg size */
        size_t est = 8192 + strlen(body) + strlen(b64) + (strlen(b64)/76)*4 + 256;
        msg_data = malloc(est);
        
        char hdr[8192];
        int hdr_len = snprintf(hdr, sizeof(hdr),
            "From: <%s>\r\nTo: <%s>\r\nSubject: %s\r\n"
            "MIME-Version: 1.0\r\n"
            "Content-Type: multipart/mixed; boundary=\"%s\"\r\n\r\n"
            "--%s\r\n"
            "Content-Type: text/plain; charset=UTF-8\r\n\r\n"
            "%s\r\n\r\n"
            "--%s\r\n"
            "Content-Type: image/png; name=\"image.png\"\r\n"
            "Content-Transfer-Encoding: base64\r\n"
            "Content-Disposition: attachment; filename=\"image.png\"\r\n\r\n",
            app->account.email, to, subj, boundary, boundary, body, boundary);
            
        strcpy(msg_data, hdr);
        msg_len = hdr_len;
        
        size_t b64_len = strlen(b64);
        for (size_t i = 0; i < b64_len; i += 76) {
            size_t chunk = (b64_len - i < 76) ? (b64_len - i) : 76;
            memcpy(msg_data + msg_len, b64 + i, chunk);
            msg_len += chunk;
            msg_data[msg_len++] = '\r';
            msg_data[msg_len++] = '\n';
        }
        g_free(b64);
        
        char end[256];
        int end_len = snprintf(end, sizeof(end), "--%s--\r\n", boundary);
        memcpy(msg_data + msg_len, end, end_len);
        msg_len += end_len;
        msg_data[msg_len] = '\0';
    } else {
        size_t est = 16384 + strlen(body);
        msg_data = malloc(est);
        msg_len = snprintf(msg_data, est,
            "From: <%s>\r\nTo: <%s>\r\nSubject: %s\r\n"
            "Content-Type: text/plain; charset=UTF-8\r\n\r\n%s\r\n",
            app->account.email, to, subj, body);
    }

    struct UploadCtx uc = { msg_data, msg_len, 0 };
    struct curl_slist *rcpt = curl_slist_append(NULL, to);

    curl_easy_setopt(curl, CURLOPT_URL,          app->account.smtp_url);
    curl_easy_setopt(curl, CURLOPT_USERNAME,     app->account.email);
    curl_easy_setopt(curl, CURLOPT_PASSWORD,     app->account.password);
    curl_easy_setopt(curl, CURLOPT_USE_SSL,      (long)CURLUSESSL_ALL);
    curl_easy_setopt(curl, CURLOPT_MAIL_FROM,    app->account.email);
    curl_easy_setopt(curl, CURLOPT_MAIL_RCPT,    rcpt);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, smtp_read_cb);
    curl_easy_setopt(curl, CURLOPT_READDATA,     &uc);
    curl_easy_setopt(curl, CURLOPT_UPLOAD,       1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT,      30L);
    curl_easy_setopt(curl, CURLOPT_VERBOSE,      0L);

    CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(rcpt);
    curl_easy_cleanup(curl);
    free(msg_data);
    return (res == CURLE_OK) ? 0 : -1;
}
