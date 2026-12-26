#ifndef XI_INTERNAL_H
#define XI_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

#include "xmpp_i18n.h"

void xi__zeroize(void *p, size_t n);

typedef struct {
    uint32_t *v;
    size_t n;
    size_t cap;
} xi_cp_buf;

void xi__cp_free(xi_cp_buf *b);
int xi__cp_push(xi_cp_buf *b, uint32_t cp);
int xi__cp_copy(const xi_cp_buf *src, xi_cp_buf *dst);
int xi__utf8_decode(const char *s, size_t n, xi_cp_buf *out);
int xi__utf8_put_cp(char *dst, size_t cap, size_t *used, uint32_t cp);
int xi__utf8_encode(const xi_cp_buf *b, char *out, size_t cap, size_t *out_len);
int xi__utf8_encode_alloc(const xi_cp_buf *b, char **out, size_t *out_len);
xi_status xi__cp_nfc(const xi_cp_buf *in, xi_cp_buf *out);
int xi__cp_is_nfc(const xi_cp_buf *in);
int xi__is_virama(uint32_t cp);
int xi__contextj_ok(const uint32_t *v, size_t n, size_t i);
int xi__is_scalar(uint32_t cp);
int xi__bidi_class(uint32_t cp);
int xi__bidi_label_ok(const uint32_t *v, size_t n, int space_as_on,
                      int skip_if_no_rtl);

enum {
    XI_PUNY_OK = 0,
    XI_PUNY_INVALID = -1,
    XI_PUNY_NOSPACE = -2,
    XI_PUNY_OVERFLOW = -3
};

int xi__punycode_encode(const uint32_t *in, size_t in_len,
                        char *out, size_t out_cap, size_t *out_len);
int xi__punycode_decode(const char *in, size_t in_len,
                        uint32_t *out, size_t out_cap, size_t *out_len);

xi_status xi__domain_uts46(const char *in, int ascii, char *out, size_t cap);

#endif
