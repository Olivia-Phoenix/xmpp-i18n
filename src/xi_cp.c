#include "xi_internal.h"

#include <stdlib.h>
#include <string.h>

#include "utf8proc.h"
#include "xi_precis_table.h"
#include "xmpp_i18n.h"

int xi_utf8_valid(const char *s, size_t n)
{
    size_t i = 0;

    if (s == NULL)
        return n == 0;
    while (i < n) {
        size_t used = 0;
        if (!xi_utf8_next(s + i, n - i, &used, NULL))
            return 0;
        i += used;
    }
    return 1;
}

int xi_utf8_next(const char *s, size_t n, size_t *used, uint32_t *cp)
{
    size_t avail;
    utf8proc_ssize_t k;
    utf8proc_int32_t v = 0;

    if (s == NULL || n == 0)
        return 0;
    avail = n < 4 ? n : 4;
    k = utf8proc_iterate((const utf8proc_uint8_t *)s, (utf8proc_ssize_t)avail,
                         &v);
    if (k <= 0 || v < 0 || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF))
        return 0;
    if (used != NULL)
        *used = (size_t)k;
    if (cp != NULL)
        *cp = (uint32_t)v;
    return 1;
}

void xi__cp_free(xi_cp_buf *b)
{
    if (b->v != NULL) {
        xi__zeroize(b->v, b->cap * sizeof(*b->v));
    }
    free(b->v);
    b->v = NULL;
    b->n = 0;
    b->cap = 0;
}

int xi__cp_push(xi_cp_buf *b, uint32_t cp)
{
    if (b->n == b->cap) {
        size_t cap = b->cap != 0 ? b->cap * 2 : 32;
        uint32_t *v = (uint32_t *)realloc(b->v, cap * sizeof(*v));

        if (v == NULL) {
            return -1;
        }
        b->v = v;
        b->cap = cap;
    }
    b->v[b->n++] = cp;
    return 0;
}

int xi__cp_copy(const xi_cp_buf *src, xi_cp_buf *dst)
{
    size_t i;

    for (i = 0; i < src->n; i++) {
        if (xi__cp_push(dst, src->v[i]) != 0) {
            return -1;
        }
    }
    return 0;
}

int xi__utf8_decode(const char *s, size_t n, xi_cp_buf *out)
{
    size_t i = 0;

    while (i < n) {
        size_t used = 0;
        uint32_t cp = 0;

        if (!xi_utf8_next(s + i, n - i, &used, &cp)) {
            return -1;
        }
        if (xi__cp_push(out, cp) != 0) {
            return -1;
        }
        i += used;
    }
    return 0;
}

int xi__utf8_put_cp(char *dst, size_t cap, size_t *used, uint32_t cp)
{
    utf8proc_uint8_t tmp[4];
    utf8proc_ssize_t n = utf8proc_encode_char((utf8proc_int32_t)cp, tmp);

    if (n <= 0 || *used + (size_t)n + 1 > cap) {
        return 1;
    }
    memcpy(dst + *used, tmp, (size_t)n);
    *used += (size_t)n;
    return 0;
}

int xi__utf8_encode(const xi_cp_buf *b, char *out, size_t cap, size_t *out_len)
{
    size_t used = 0;
    size_t i;

    if (out == NULL || cap == 0) {
        return 1;
    }
    for (i = 0; i < b->n; i++) {
        if (xi__utf8_put_cp(out, cap, &used, b->v[i]) != 0) {
            return 1;
        }
    }
    out[used] = '\0';
    if (out_len != NULL) {
        *out_len = used;
    }
    return 0;
}

int xi__utf8_encode_alloc(const xi_cp_buf *b, char **out, size_t *out_len)
{
    size_t cap;
    size_t used = 0;
    size_t i;
    char *s;

    if (out == NULL || out_len == NULL) {
        return -1;
    }
    if (b->n > (size_t)-1 / 4 - 1) {
        return -1;
    }
    cap = b->n * 4 + 1;
    s = (char *)malloc(cap);
    if (s == NULL) {
        return -1;
    }
    for (i = 0; i < b->n; i++) {
        if (xi__utf8_put_cp(s, cap, &used, b->v[i]) != 0) {
            xi__zeroize(s, cap);
            free(s);
            return -1;
        }
    }
    s[used] = '\0';
    *out = s;
    *out_len = used;
    return 0;
}

xi_status xi__cp_nfc(const xi_cp_buf *in, xi_cp_buf *out)
{
    char *bytes = NULL;
    size_t bytes_len = 0;
    utf8proc_uint8_t *nfc = NULL;
    utf8proc_ssize_t nfc_len;
    int rc;

    if (xi__utf8_encode_alloc(in, &bytes, &bytes_len) != 0) {
        return XI_ENOMEM;
    }
    nfc_len = utf8proc_map((const utf8proc_uint8_t *)bytes,
                           (utf8proc_ssize_t)bytes_len, &nfc,
                           UTF8PROC_STABLE | UTF8PROC_COMPOSE);
    xi__zeroize(bytes, bytes_len + 1);
    free(bytes);
    if (nfc_len < 0) {
        utf8proc_free(nfc);
        return nfc_len == UTF8PROC_ERROR_NOMEM ? XI_ENOMEM : XI_EINVAL;
    }
    rc = xi__utf8_decode((const char *)nfc, (size_t)nfc_len, out);
    if (nfc != NULL && nfc_len >= 0) {
        xi__zeroize(nfc, (size_t)nfc_len + 1);
    }
    utf8proc_free(nfc);
    return rc != 0 ? XI_EINVAL : XI_OK;
}

int xi__cp_is_nfc(const xi_cp_buf *in)
{
    xi_cp_buf norm = {0};
    xi_status st = xi__cp_nfc(in, &norm);
    int ok = st == XI_OK && norm.n == in->n &&
             (norm.n == 0 ||
              memcmp(norm.v, in->v, norm.n * sizeof(*norm.v)) == 0);

    xi__cp_free(&norm);
    return ok;
}

int xi__is_virama(uint32_t cp)
{
    return utf8proc_get_property((utf8proc_int32_t)cp)->combining_class == 9;
}

int xi__contextj_ok(const uint32_t *v, size_t n, size_t i)
{
    uint32_t cp = v[i];

    if (cp == 0x200D) {
        return i > 0 && xi__is_virama(v[i - 1]);
    }
    if (cp == 0x200C) {
        size_t j;
        uint8_t prev;
        uint8_t next;

        if (i > 0 && xi__is_virama(v[i - 1])) {
            return 1;
        }
        j = i;
        while (j > 0 && xi_precis_joining_of(v[j - 1]) == XI_JOIN_T) {
            j--;
        }
        if (j == 0) {
            return 0;
        }
        prev = xi_precis_joining_of(v[j - 1]);
        if (prev != XI_JOIN_L && prev != XI_JOIN_D) {
            return 0;
        }
        j = i + 1;
        while (j < n && xi_precis_joining_of(v[j]) == XI_JOIN_T) {
            j++;
        }
        if (j >= n) {
            return 0;
        }
        next = xi_precis_joining_of(v[j]);
        return next == XI_JOIN_R || next == XI_JOIN_D;
    }
    return 0;
}

int xi__is_scalar(uint32_t cp)
{
    return cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF);
}

int xi__bidi_class(uint32_t cp)
{
    return (int)utf8proc_get_property((utf8proc_int32_t)cp)->bidi_class;
}

static int bidi_class_for(uint32_t cp, int space_as_on)
{
    if (space_as_on && cp == 0x20) {
        return UTF8PROC_BIDI_CLASS_ON;
    }
    return xi__bidi_class(cp);
}

int xi__bidi_label_ok(const uint32_t *v, size_t n, int space_as_on,
                      int skip_if_no_rtl)
{
    int has_rtl = 0;
    int has_en = 0;
    int has_an = 0;
    int first;
    int rtl;
    size_t end;
    size_t i;

    for (i = 0; i < n; i++) {
        int b = bidi_class_for(v[i], space_as_on);

        if (b == UTF8PROC_BIDI_CLASS_R || b == UTF8PROC_BIDI_CLASS_AL ||
            b == UTF8PROC_BIDI_CLASS_AN) {
            has_rtl = 1;
        }
        if (b == UTF8PROC_BIDI_CLASS_EN) {
            has_en = 1;
        }
        if (b == UTF8PROC_BIDI_CLASS_AN) {
            has_an = 1;
        }
    }
    if (skip_if_no_rtl && !has_rtl) {
        return 1;
    }
    if (n == 0) {
        return 0;
    }
    first = bidi_class_for(v[0], space_as_on);
    if (first != UTF8PROC_BIDI_CLASS_L && first != UTF8PROC_BIDI_CLASS_R &&
        first != UTF8PROC_BIDI_CLASS_AL) {
        return 0;
    }
    rtl = first == UTF8PROC_BIDI_CLASS_R || first == UTF8PROC_BIDI_CLASS_AL;
    for (i = 0; i < n; i++) {
        int b = bidi_class_for(v[i], space_as_on);

        if (rtl) {
            if (b != UTF8PROC_BIDI_CLASS_R && b != UTF8PROC_BIDI_CLASS_AL &&
                b != UTF8PROC_BIDI_CLASS_AN && b != UTF8PROC_BIDI_CLASS_EN &&
                b != UTF8PROC_BIDI_CLASS_ES && b != UTF8PROC_BIDI_CLASS_CS &&
                b != UTF8PROC_BIDI_CLASS_ET && b != UTF8PROC_BIDI_CLASS_ON &&
                b != UTF8PROC_BIDI_CLASS_BN &&
                b != UTF8PROC_BIDI_CLASS_NSM) {
                return 0;
            }
        } else {
            if (b != UTF8PROC_BIDI_CLASS_L && b != UTF8PROC_BIDI_CLASS_EN &&
                b != UTF8PROC_BIDI_CLASS_ES && b != UTF8PROC_BIDI_CLASS_CS &&
                b != UTF8PROC_BIDI_CLASS_ET && b != UTF8PROC_BIDI_CLASS_ON &&
                b != UTF8PROC_BIDI_CLASS_BN &&
                b != UTF8PROC_BIDI_CLASS_NSM) {
                return 0;
            }
        }
    }
    if (rtl && has_en && has_an) {
        return 0;
    }
    end = n;
    while (end > 0 &&
           xi__bidi_class(v[end - 1]) == UTF8PROC_BIDI_CLASS_NSM) {
        end--;
    }
    if (end == 0) {
        return 0;
    }
    {
        int last = xi__bidi_class(v[end - 1]);

        if (rtl) {
            if (last != UTF8PROC_BIDI_CLASS_R &&
                last != UTF8PROC_BIDI_CLASS_AL &&
                last != UTF8PROC_BIDI_CLASS_EN &&
                last != UTF8PROC_BIDI_CLASS_AN) {
                return 0;
            }
        } else if (last != UTF8PROC_BIDI_CLASS_L &&
                   last != UTF8PROC_BIDI_CLASS_EN) {
            return 0;
        }
    }
    return 1;
}
