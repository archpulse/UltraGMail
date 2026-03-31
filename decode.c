/*
 * ╔══════════════════════════════════════════════════╗
 * ║  UltraGMail v3.0 — decode.c                      ║
 * ║  Base64, Quoted-Printable, MIME text extractor   ║
 * ╚══════════════════════════════════════════════════╝
 */
#include "ultragmail.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <strings.h>  /* strncasecmp */

/* ═══════════════  Base64 Decoder  ══════════════════ */

static const unsigned char B64_TABLE[256] = {
    ['A']=0, ['B']=1, ['C']=2, ['D']=3, ['E']=4, ['F']=5, ['G']=6, ['H']=7,
    ['I']=8, ['J']=9, ['K']=10,['L']=11,['M']=12,['N']=13,['O']=14,['P']=15,
    ['Q']=16,['R']=17,['S']=18,['T']=19,['U']=20,['V']=21,['W']=22,['X']=23,
    ['Y']=24,['Z']=25,
    ['a']=26,['b']=27,['c']=28,['d']=29,['e']=30,['f']=31,['g']=32,['h']=33,
    ['i']=34,['j']=35,['k']=36,['l']=37,['m']=38,['n']=39,['o']=40,['p']=41,
    ['q']=42,['r']=43,['s']=44,['t']=45,['u']=46,['v']=47,['w']=48,['x']=49,
    ['y']=50,['z']=51,
    ['0']=52,['1']=53,['2']=54,['3']=55,['4']=56,['5']=57,['6']=58,['7']=59,
    ['8']=60,['9']=61,['+']=62,['/']=63,
};

static int is_b64_char(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '+' || c == '/' || c == '=';
}

unsigned char *base64_decode(const char *input, size_t in_len, size_t *out_len) {
    if (!input || in_len == 0) { *out_len = 0; return NULL; }

    /* Allocate output: every 4 base64 chars → 3 bytes */
    size_t alloc = (in_len / 4 + 1) * 3 + 4;
    unsigned char *out = malloc(alloc);
    if (!out) { *out_len = 0; return NULL; }

    size_t o = 0;
    unsigned int accum = 0;
    int bits = 0;

    for (size_t i = 0; i < in_len; i++) {
        unsigned char c = (unsigned char)input[i];
        if (c == '=') break;                /* padding → done */
        if (!is_b64_char(c)) continue;      /* skip whitespace/newlines */

        accum = (accum << 6) | B64_TABLE[c];
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out[o++] = (unsigned char)((accum >> bits) & 0xFF);
        }
    }
    out[o] = '\0';
    *out_len = o;
    return out;
}

/* ═══════════════  Quoted-Printable Decoder  ════════ */

size_t qp_decode(const char *input, size_t in_len, char *out) {
    size_t w = 0;
    for (size_t r = 0; r < in_len; ) {
        if (input[r] == '=') {
            if (r + 2 < in_len && input[r+1] != '\r' && input[r+1] != '\n') {
                char hex[3] = { input[r+1], input[r+2], 0 };
                out[w++] = (char)strtol(hex, NULL, 16);
                r += 3;
            } else {
                /* Soft line break — skip =\r\n or =\n */
                if (r + 2 < in_len && input[r+1] == '\r' && input[r+2] == '\n') r += 3;
                else if (r + 1 < in_len && input[r+1] == '\n') r += 2;
                else r++;
            }
        } else {
            out[w++] = input[r++];
        }
    }
    out[w] = '\0';
    return w;
}

/* ═══════════════  MIME Parser  ═════════════════════ */

/* case-insensitive strstr */
static const char *ci_strstr(const char *haystack, const char *needle) {
    if (!haystack || !needle) return NULL;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p; p++) {
        if (strncasecmp(p, needle, nlen) == 0) return p;
    }
    return NULL;
}

/* Find the end of MIME headers (double CRLF or double LF) */
static const char *find_body_start(const char *s) {
    const char *p = strstr(s, "\r\n\r\n");
    if (p) return p + 4;
    p = strstr(s, "\n\n");
    if (p) return p + 2;
    return NULL;
}

/* Extract Content-Transfer-Encoding from a part's headers.
 * Returns: 'b' = base64, 'q' = quoted-printable, '7' = 7bit/8bit/plain */
static char detect_encoding(const char *headers, size_t hdr_len) {
    /* Search within header region only */
    for (size_t i = 0; i + 27 < hdr_len; i++) {
        if (strncasecmp(headers + i, "Content-Transfer-Encoding:", 26) == 0) {
            const char *val = headers + i + 26;
            while (*val == ' ' || *val == '\t') val++;
            if (strncasecmp(val, "base64", 6) == 0) return 'b';
            if (strncasecmp(val, "quoted-printable", 16) == 0) return 'q';
            return '7';
        }
    }
    return '7';
}

/* Extract boundary string from Content-Type header.
 * Returns malloc'd string or NULL. */
static char *extract_boundary(const char *headers) {
    const char *p = ci_strstr(headers, "boundary=");
    if (!p) return NULL;
    p += 9;
    char delim = 0;
    if (*p == '"') { delim = '"'; p++; }
    else if (*p == '\'') { delim = '\''; p++; }

    const char *end;
    if (delim) {
        end = strchr(p, delim);
    } else {
        end = p;
        while (*end && *end != '\r' && *end != '\n' && *end != ';' && *end != ' ')
            end++;
    }
    if (!end || end <= p) return NULL;

    size_t blen = (size_t)(end - p);
    char *boundary = malloc(blen + 3); /* --boundary */
    if (!boundary) return NULL;
    boundary[0] = '-';
    boundary[1] = '-';
    memcpy(boundary + 2, p, blen);
    boundary[blen + 2] = '\0';
    return boundary;
}

/* Check if a part is text/plain or text/html */
static int get_text_part_type(const char *part_headers, size_t hdr_len) {
    for (size_t i = 0; i + 13 < hdr_len; i++) {
        if (strncasecmp(part_headers + i, "Content-Type:", 13) == 0) {
            const char *val = part_headers + i + 13;
            while (*val == ' ' || *val == '\t') val++;
            if (strncasecmp(val, "text/plain", 10) == 0) return 1;
            if (strncasecmp(val, "text/html", 9) == 0) return 2;
            /* If Content-Type is something else */
            return 0;
        }
    }
    /* No Content-Type → assume text/plain for simple messages */
    return 1;
}

void mime_extract_parts(const char *raw, size_t raw_len, char **out_text, uint8_t **out_img, size_t *out_img_len) {
    if (out_text) *out_text = NULL;
    if (out_img) *out_img = NULL;
    if (out_img_len) *out_img_len = 0;

    if (!raw || raw_len == 0) return;

    char *work = malloc(raw_len + 1);
    if (!work) return;
    memcpy(work, raw, raw_len);
    work[raw_len] = '\0';

    char *boundary = NULL;
    const char *ct = ci_strstr(work, "Content-Type:");
    if (ct) {
        const char *mp = ci_strstr(ct, "multipart/");
        const char *body_sep = find_body_start(work);
        if (mp && body_sep && mp < body_sep) {
            boundary = extract_boundary(ct);
        }
    }

    if (boundary) {
        const char *part = strstr(work, boundary);
        int has_text = 0;
        char *html_part = NULL;

        while (part) {
            part += strlen(boundary);
            if (part[0] == '-' && part[1] == '-') break;
            if (*part == '\r') part++;
            if (*part == '\n') part++;

            const char *nnext = strstr(part, boundary);
            if (!nnext) nnext = work + raw_len;

            const char *body_p = find_body_start(part);
            if (!body_p || body_p > nnext) {
                part = nnext; continue;
            }

            size_t h_len = (size_t)(body_p - part);
            int part_type = get_text_part_type(part, h_len);
            
            int is_img = 0;
            for (size_t i = 0; i + 13 < h_len; i++) {
                if (strncasecmp(part + i, "Content-Type:", 13) == 0) {
                    const char *val = part + i + 13;
                    while (*val == ' ' || *val == '\t') val++;
                    if (strncasecmp(val, "image/", 6) == 0) { is_img = 1; break; }
                }
            }

            size_t b_len = (size_t)(nnext - body_p);
            while (b_len > 0 && (body_p[b_len-1] == '\r' || body_p[b_len-1] == '\n')) b_len--;

            char enc = detect_encoding(part, h_len);

            if (part_type > 0 && !has_text) {
                char *extracted = NULL;
                if (enc == 'b') {
                    size_t dec_len = 0;
                    unsigned char *dec = base64_decode(body_p, b_len, &dec_len);
                    if (dec && dec_len > 0) {
                        extracted = malloc(dec_len + 1);
                        memcpy(extracted, dec, dec_len);
                        extracted[dec_len] = '\0';
                        free(dec);
                    }
                } else if (enc == 'q') {
                    extracted = malloc(b_len + 1);
                    if (extracted) {
                        size_t w = qp_decode(body_p, b_len, extracted);
                        extracted[w] = '\0';
                    }
                } else {
                    extracted = malloc(b_len + 1);
                    if (extracted) { memcpy(extracted, body_p, b_len); extracted[b_len] = '\0'; }
                }
                if (extracted) {
                    size_t rl = strlen(extracted);
                    while (rl > 0 && isspace((unsigned char)extracted[rl-1])) extracted[--rl] = '\0';
                    if (part_type == 1) { /* text/plain */
                        if (out_text) *out_text = extracted;
                        else free(extracted);
                        has_text = 1; /* Plain text wins */
                    } else if (part_type == 2) { /* text/html */
                        if (!html_part) html_part = extracted;
                        else free(extracted);
                    }
                }
            } else if (is_img && out_img && enc == 'b') {
                size_t temp_len = 0;
                uint8_t *temp_img = base64_decode(body_p, b_len, &temp_len);
                if (temp_img) {
                    if (temp_len > *out_img_len) {
                        free(*out_img);
                        *out_img = temp_img;
                        *out_img_len = temp_len;
                    } else {
                        free(temp_img);
                    }
                }
            }

            part = nnext;
        }
        if (!has_text && html_part && out_text) {
            *out_text = html_part;
            html_part = NULL;
        }
        if (html_part) free(html_part);
        free(boundary);
    } else {
        const char *body_p = find_body_start(work);
        if (body_p) {
            size_t h_len = (size_t)(body_p - work);
            int part_type = get_text_part_type(work, h_len);
            if (part_type > 0 && out_text) {
                size_t b_len = raw_len - h_len;
                const char *end_b = strstr(body_p, "\r\n--");
                if (end_b) b_len = (size_t)(end_b - body_p);
                char enc = detect_encoding(work, h_len);
                
                if (enc == 'b') {
                    size_t dec_len = 0;
                    unsigned char *dec = base64_decode(body_p, b_len, &dec_len);
                    if (dec && dec_len > 0) {
                        *out_text = malloc(dec_len + 1);
                        memcpy(*out_text, dec, dec_len);
                        (*out_text)[dec_len] = '\0';
                        free(dec);
                    }
                } else if (enc == 'q') {
                    *out_text = malloc(b_len + 1);
                    if (*out_text) {
                        size_t w = qp_decode(body_p, b_len, *out_text);
                        (*out_text)[w] = '\0';
                    }
                } else {
                    *out_text = malloc(b_len + 1);
                    if (*out_text) { memcpy(*out_text, body_p, b_len); (*out_text)[b_len] = '\0'; }
                }
                if (*out_text) {
                    size_t rl = strlen(*out_text);
                    while (rl > 0 && isspace((unsigned char)(*out_text)[rl-1])) (*out_text)[--rl] = '\0';
                }
            }
        }
    }
    free(work);
}

void decode_rfc2047(char *hdr) {
    if (!hdr) return;
    char *out = malloc(strlen(hdr) + 1);
    if (!out) return;
    char *wp = out;
    const char *rp = hdr;

    while (*rp) {
        if (strncmp(rp, "=?", 2) == 0) {
            const char *end = strstr(rp + 2, "?=");
            if (end) {
                const char *q1 = strchr(rp + 2, '?');
                if (q1 && q1 < end) {
                    const char *q2 = strchr(q1 + 1, '?');
                    if (q2 && q2 < end) {
                        char enc = tolower((unsigned char)*(q1 + 1));
                        size_t text_len = end - q2 - 1;
                        if (enc == 'b') {
                            size_t dec_len = 0;
                            char *enc_text = malloc(text_len + 1);
                            memcpy(enc_text, q2 + 1, text_len);
                            enc_text[text_len] = '\0';
                            unsigned char *dec = base64_decode(enc_text, text_len, &dec_len);
                            free(enc_text);
                            if (dec) {
                                memcpy(wp, dec, dec_len); wp += dec_len; free(dec);
                                rp = end + 2;
                                while (*rp == ' ' || *rp == '\t') rp++;
                                continue;
                            }
                        } else if (enc == 'q') {
                            char *enc_text = malloc(text_len + 1);
                            memcpy(enc_text, q2 + 1, text_len);
                            enc_text[text_len] = '\0';
                            for (size_t i = 0; i < text_len; i++) {
                                if (enc_text[i] == '_') enc_text[i] = ' ';
                            }
                            size_t dec_len = qp_decode(enc_text, text_len, wp);
                            free(enc_text);
                            wp += dec_len;
                            rp = end + 2;
                            while (*rp == ' ' || *rp == '\t') rp++;
                            continue;
                        }
                    }
                }
            }
        }
        *wp++ = *rp++;
    }
    *wp = '\0';
    strcpy(hdr, out);
    free(out);
}

static char *html_unescape_and_escape_pango(const char *text) {
    if (!text) return g_strdup("");
    GString *out = g_string_new("");
    const char *p = text;
    while (*p) {
        if (*p == '&') {
            if (strncasecmp(p, "&nbsp;", 6) == 0) { g_string_append_c(out, ' '); p += 6; }
            else if (strncasecmp(p, "&lt;", 4) == 0) { g_string_append(out, "&lt;"); p += 4; }
            else if (strncasecmp(p, "&gt;", 4) == 0) { g_string_append(out, "&gt;"); p += 4; }
            else if (strncasecmp(p, "&amp;", 5) == 0) { g_string_append(out, "&amp;"); p += 5; }
            else if (strncasecmp(p, "&quot;", 6) == 0) { g_string_append(out, "&quot;"); p += 6; }
            else if (strncasecmp(p, "&#39;", 5) == 0) { g_string_append_c(out, '\''); p += 5; }
            else { g_string_append(out, "&amp;"); p++; }
        } else if (*p == '<') {
            g_string_append(out, "&lt;"); p++;
        } else if (*p == '>') {
            g_string_append(out, "&gt;"); p++;
        } else {
            g_string_append_c(out, *p); p++;
        }
    }
    return g_string_free(out, FALSE);
}

char *html_to_pango(const char *html) {
    if (!html) return g_strdup("");
    GString *res = g_string_new("");
    const char *p = html;

    int in_head = 0, in_style = 0, in_script = 0;

    while (*p) {
        if (*p == '<') {
            const char *end = strchr(p, '>');
            if (!end) { p++; continue; }
            size_t tag_len = end - p + 1;
            char *tag = g_strndup(p, tag_len);
            char *tag_lower = g_ascii_strdown(tag, -1);

            if (g_str_has_prefix(tag_lower, "<head")) in_head = 1;
            else if (g_str_has_prefix(tag_lower, "</head>")) in_head = 0;
            else if (g_str_has_prefix(tag_lower, "<style")) in_style = 1;
            else if (g_str_has_prefix(tag_lower, "</style>")) in_style = 0;
            else if (g_str_has_prefix(tag_lower, "<script")) in_script = 1;
            else if (g_str_has_prefix(tag_lower, "</script>")) in_script = 0;
            else if (!in_head && !in_style && !in_script) {
                if (g_str_has_prefix(tag_lower, "<br") || g_str_has_prefix(tag_lower, "</div>") || g_str_has_prefix(tag_lower, "</p>")) {
                    g_string_append_c(res, '\n');
                } else if (g_str_has_prefix(tag_lower, "<b>") || g_str_has_prefix(tag_lower, "</b>") || 
                           g_str_has_prefix(tag_lower, "<i>") || g_str_has_prefix(tag_lower, "</i>")) {
                    g_string_append(res, tag_lower);
                } else if (g_str_has_prefix(tag_lower, "<strong>")) g_string_append(res, "<b>");
                else if (g_str_has_prefix(tag_lower, "</strong>")) g_string_append(res, "</b>");
                else if (g_str_has_prefix(tag_lower, "<em>")) g_string_append(res, "<i>");
                else if (g_str_has_prefix(tag_lower, "</em>")) g_string_append(res, "</i>");
                else if (g_str_has_prefix(tag_lower, "<a ") && strcasestr(p, "href=")) {
                    const char *h = strcasestr(p, "href=");
                    char quote = 0;
                    h += 5;
                    if (*h == '"' || *h == '\'') { quote = *h; h++; }
                    const char *h_end = quote ? strchr(h, quote) : strchr(h, ' ');
                    if (!h_end || h_end > end) h_end = strchr(h, '>');
                    if (h_end) {
                        char *url = g_strndup(h, h_end - h);
                        char *esc_url = g_markup_escape_text(url, -1);
                        g_string_append_printf(res, "<a href=\"%s\">", esc_url);
                        g_free(esc_url);
                        g_free(url);
                    } else {
                        g_string_append(res, "<a>");
                    }
                } else if (g_str_has_prefix(tag_lower, "</a>")) {
                    g_string_append(res, "</a>");
                }
            }
            g_free(tag_lower);
            g_free(tag);
            p = end + 1;
        } else {
            const char *next = strchr(p, '<');
            if (!next) next = p + strlen(p);
            if (!in_head && !in_style && !in_script) {
                char *text = g_strndup(p, next - p);
                char *esc = html_unescape_and_escape_pango(text);
                g_string_append(res, esc);
                g_free(esc);
                g_free(text);
            }
            p = next;
        }
    }
    return g_string_free(res, FALSE);
}
