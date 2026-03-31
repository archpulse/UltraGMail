/*
 * ╔══════════════════════════════════════════════════╗
 * ║  UltraGMail v3.0 — decode.h                      ║
 * ║  Base64, Quoted-Printable, MIME parsing          ║
 * ╚══════════════════════════════════════════════════╝
 */
#ifndef DECODE_H
#define DECODE_H

#include <stddef.h>
#include <stdint.h>

/* ── Base64 ────────────────────────────────────────── */
/*  Decodes a Base64-encoded string.
 *  Returns a newly malloc'd buffer (caller must free).
 *  Sets *out_len to the decoded byte count.
 *  Returns NULL on error. */
unsigned char *base64_decode(const char *input, size_t in_len, size_t *out_len);

/* ── Quoted-Printable ──────────────────────────────── */
/*  Decodes QP in-place, writing result to 'out'.
 *  Returns bytes written. 'out' must be at least in_len bytes. */
size_t qp_decode(const char *input, size_t in_len, char *out);

/* ── MIME parser ───────────────────────────────────── */
void decode_rfc2047(char *hdr);

/*  Extracts the text/plain body and first image payload from raw MIME message.
 *  Returns allocated buffers in out_text and out_img. */
void mime_extract_parts(const char *raw, size_t raw_len, char **out_text, uint8_t **out_img, size_t *out_img_len);

char *html_to_pango(const char *html);

#endif
