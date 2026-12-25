#ifndef XI_INTERNAL_H
#define XI_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

#include "xmpp_i18n.h"

void xi__zeroize(void *p, size_t n);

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
