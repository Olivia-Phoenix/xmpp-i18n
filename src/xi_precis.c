#include "xmpp_i18n.h"
#include "xi_internal.h"

#include <stdlib.h>
#include <string.h>

#include "utf8proc.h"
#include "xi_precis_table.h"

typedef struct {
    uint32_t *v;
    size_t n;
    size_t cap;
} cp_buf;

static void cp_free(cp_buf *b)
{
    if (b->v != NULL) {
        xi__zeroize(b->v, b->cap * sizeof(*b->v));
    }
    free(b->v);
    b->v = NULL;
    b->n = 0;
    b->cap = 0;
}

static int cp_push(cp_buf *b, uint32_t cp)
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

static int decode_utf8(const char *in, cp_buf *out)
{
    size_t len = strlen(in);
    size_t i = 0;

    while (i < len) {
        utf8proc_int32_t cp;
        utf8proc_ssize_t used = utf8proc_iterate(
            (const utf8proc_uint8_t *)in + i, (utf8proc_ssize_t)(len - i),
            &cp);

        if (used <= 0 || cp < 0 || cp > 0x10FFFF) {
            return -1;
        }
        if (cp_push(out, (uint32_t)cp) != 0) {
            return -1;
        }
        i += (size_t)used;
    }
    return 0;
}

static int encode_cps(const cp_buf *b, char **out, size_t *out_len)
{
    size_t cap = b->n * 4 + 1;
    size_t o = 0;
    size_t i;
    char *s = (char *)malloc(cap);

    if (s == NULL) {
        return -1;
    }
    for (i = 0; i < b->n; i++) {
        utf8proc_ssize_t n = utf8proc_encode_char(
            (utf8proc_int32_t)b->v[i], (utf8proc_uint8_t *)s + o);

        if (n <= 0 || o + (size_t)n + 1 > cap) {
            xi__zeroize(s, cap);
            free(s);
            return -1;
        }
        o += (size_t)n;
    }
    s[o] = '\0';
    *out = s;
    *out_len = o;
    return 0;
}

static int ascii_prepare(const char *in, size_t n, char *out, size_t cap,
                         int username)
{
    size_t i;

    if (n == 0) {
        return XI_EINVAL;
    }
    if (username) {
        if (in[0] == ' ' || in[n - 1] == ' ' || strstr(in, "  ") != NULL) {
            return XI_EINVAL;
        }
    }
    if (n + 1 > cap) {
        return XI_ENOSPC;
    }
    for (i = 0; i < n; i++) {
        unsigned char ch = (unsigned char)in[i];

        if (ch < 0x20 || ch > 0x7E) {
            return -1; /* not ASCII; caller takes the full path */
        }
        if (username && ch >= 'A' && ch <= 'Z') {
            ch = (unsigned char)(ch - 'A' + 'a');
        }
        out[i] = (char)ch;
    }
    out[n] = '\0';
    return XI_OK;
}

static int class_of(uint32_t cp)
{
    return (int)xi_precis_class(cp);
}

static int bidi_ok(const uint32_t *v, size_t n)
{
    int has_rtl = 0;
    int has_en = 0;
    int has_an = 0;
    int first;
    int rtl;
    size_t i;

    for (i = 0; i < n; i++) {
        int b = utf8proc_get_property((utf8proc_int32_t)v[i])->bidi_class;

        if (v[i] == 0x20) {
            b = UTF8PROC_BIDI_CLASS_ON;
        }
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
    if (!has_rtl) {
        return 1;
    }
    first = utf8proc_get_property((utf8proc_int32_t)v[0])->bidi_class;
    if (v[0] == 0x20) {
        first = UTF8PROC_BIDI_CLASS_ON;
    }
    if (first != UTF8PROC_BIDI_CLASS_L && first != UTF8PROC_BIDI_CLASS_R &&
        first != UTF8PROC_BIDI_CLASS_AL) {
        return 0;
    }
    rtl = first == UTF8PROC_BIDI_CLASS_R || first == UTF8PROC_BIDI_CLASS_AL;

    for (i = 0; i < n; i++) {
        int b = utf8proc_get_property((utf8proc_int32_t)v[i])->bidi_class;

        if (v[i] == 0x20) {
            b = UTF8PROC_BIDI_CLASS_ON;
        }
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
    i = n;
    while (i > 0 &&
           utf8proc_get_property((utf8proc_int32_t)v[i - 1])->bidi_class ==
               UTF8PROC_BIDI_CLASS_NSM) {
        i--;
    }
    if (i == 0) {
        return 0;
    }
    {
        int last = utf8proc_get_property(
                       (utf8proc_int32_t)v[i - 1])->bidi_class;

        if (rtl) {
            if (last != UTF8PROC_BIDI_CLASS_R && last != UTF8PROC_BIDI_CLASS_AL &&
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

static int is_virama(uint32_t cp)
{
    return utf8proc_get_property((utf8proc_int32_t)cp)->combining_class == 9;
}

static int has_script(const uint32_t *v, size_t n, uint8_t script)
{
    size_t i;

    for (i = 0; i < n; i++) {
        if (xi_precis_script_of(v[i]) == script) {
            return 1;
        }
    }
    return 0;
}

static int context_ok(const uint32_t *v, size_t n, size_t i, int identifier)
{
    uint32_t cp = v[i];
    int cls = class_of(cp);

    if (identifier && cls == XI_PRECIS_DISALLOWED) {
        return 0;
    }
    if (cls == XI_PRECIS_PVALID || cls == XI_PRECIS_DISALLOWED) {
        return 1;
    }
    if (cls == XI_PRECIS_CONTEXTJ) {
        if (cp == 0x200D) {
            return i > 0 && is_virama(v[i - 1]);
        }
        if (cp == 0x200C) {
            size_t j;

            if (i > 0 && is_virama(v[i - 1])) {
                return 1;
            }
            j = i;
            while (j > 0 && xi_precis_joining_of(v[j - 1]) == XI_JOIN_T) {
                j--;
            }
            if (j == 0) {
                return 0;
            }
            {
                uint8_t prev = xi_precis_joining_of(v[j - 1]);

                if (prev != XI_JOIN_L && prev != XI_JOIN_D) {
                    return 0;
                }
            }
            j = i + 1;
            while (j < n && xi_precis_joining_of(v[j]) == XI_JOIN_T) {
                j++;
            }
            if (j >= n) {
                return 0;
            }
            {
                uint8_t next = xi_precis_joining_of(v[j]);

                return next == XI_JOIN_R || next == XI_JOIN_D;
            }
        }
        return 0;
    }
    switch (cp) {
    case 0x00B7:
        return i > 0 && i + 1 < n && v[i - 1] == 0x006C &&
               v[i + 1] == 0x006C;
    case 0x0375:
        return i + 1 < n &&
               xi_precis_script_of(v[i + 1]) == XI_SCRIPT_GREEK;
    case 0x05F3:
    case 0x05F4:
        return i > 0 && xi_precis_script_of(v[i - 1]) == XI_SCRIPT_HEBREW;
    case 0x30FB:
        return has_script(v, n, XI_SCRIPT_HIRAGANA) ||
               has_script(v, n, XI_SCRIPT_KATAKANA) ||
               has_script(v, n, XI_SCRIPT_HAN);
    default:
        if (cp >= 0x0660 && cp <= 0x0669) {
            size_t k;

            for (k = 0; k < n; k++) {
                if (v[k] >= 0x06F0 && v[k] <= 0x06F9) {
                    return 0;
                }
            }
            return 1;
        }
        if (cp >= 0x06F0 && cp <= 0x06F9) {
            size_t k;

            for (k = 0; k < n; k++) {
                if (v[k] >= 0x0660 && v[k] <= 0x0669) {
                    return 0;
                }
            }
            return 1;
        }
        return 0;
    }
}

static int append_width_mapped(cp_buf *out, uint32_t cp)
{
    const utf8proc_property_t *prop =
        utf8proc_get_property((utf8proc_int32_t)cp);

    if (prop->decomp_type == UTF8PROC_DECOMP_TYPE_WIDE ||
        prop->decomp_type == UTF8PROC_DECOMP_TYPE_NARROW) {
        utf8proc_int32_t tmp[8];
        utf8proc_ssize_t n = utf8proc_decompose_char(
            (utf8proc_int32_t)cp, tmp, 8,
            UTF8PROC_COMPAT | UTF8PROC_DECOMPOSE, NULL);
        utf8proc_ssize_t i;

        if (n <= 0 || n > 8) {
            return -1;
        }
        for (i = 0; i < n; i++) {
            if (cp_push(out, (uint32_t)tmp[i]) != 0) {
                return -1;
            }
        }
        return 0;
    }
    return cp_push(out, cp);
}

static int append_lower(cp_buf *out, uint32_t cp)
{
    uint32_t mapped[3];
    int n = xi_precis_lower_override(cp, mapped);

    if (n > 0) {
        int i;

        for (i = 0; i < n; i++) {
            if (cp_push(out, mapped[i]) != 0) {
                return -1;
            }
        }
        return 0;
    }
    return cp_push(out, (uint32_t)utf8proc_tolower((utf8proc_int32_t)cp));
}

static xi_status prepare_once(int username, const char *in, char **out)
{
    cp_buf src = {0};
    cp_buf mapped = {0};
    cp_buf lowered = {0};
    cp_buf normal = {0};
    char *bytes = NULL;
    size_t bytes_len = 0;
    utf8proc_uint8_t *nfc = NULL;
    utf8proc_ssize_t nfc_len = -1;
    xi_status status = XI_EINVAL;
    size_t i;

    if (decode_utf8(in, &src) != 0) {
        goto done;
    }
    if (src.n == 0) {
        goto done;
    }
    for (i = 0; i < src.n; i++) {
        uint32_t cp = src.v[i];

        if (username) {
            if (cp == 0x20) {
                if (i == 0 || i + 1 == src.n || src.v[i - 1] == 0x20) {
                    goto done;
                }
                if (cp_push(&mapped, cp) != 0) {
                    goto done;
                }
                continue;
            }
            if (append_width_mapped(&mapped, cp) != 0) {
                goto done;
            }
        } else {
            if (utf8proc_category((utf8proc_int32_t)cp) ==
                    UTF8PROC_CATEGORY_ZS &&
                cp != 0x20) {
                cp = 0x20;
            }
            if (!xi_precis_freeform(cp)) {
                goto done;
            }
            if (cp_push(&mapped, cp) != 0) {
                goto done;
            }
        }
    }
    for (i = 0; i < mapped.n; i++) {
        uint32_t cp = mapped.v[i];

        if (username && cp == 0x20) {
            continue;
        }
        if (username) {
            int cls = class_of(cp);

            if (cls == XI_PRECIS_DISALLOWED) {
                goto done;
            }
        }
        if (!context_ok(mapped.v, mapped.n, i, username)) {
            goto done;
        }
    }
    for (i = 0; i < mapped.n; i++) {
        if (username) {
            if (append_lower(&lowered, mapped.v[i]) != 0) {
                goto done;
            }
        } else {
            if (cp_push(&lowered, mapped.v[i]) != 0) {
                goto done;
            }
        }
    }
    if (lowered.n == 0) {
        goto done;
    }
    if (encode_cps(&lowered, &bytes, &bytes_len) != 0) {
        goto done;
    }
    nfc_len = utf8proc_map((const utf8proc_uint8_t *)bytes,
                           (utf8proc_ssize_t)bytes_len, &nfc,
                           UTF8PROC_STABLE | UTF8PROC_COMPOSE);
    if (nfc_len < 0) {
        status = nfc_len == UTF8PROC_ERROR_NOMEM ? XI_ENOMEM : XI_EINVAL;
        goto done;
    }
    if (nfc_len == 0) {
        goto done;
    }
    if (decode_utf8((const char *)nfc, &normal) != 0) {
        goto done;
    }
    if (username && !bidi_ok(normal.v, normal.n)) {
        goto done;
    }
    *out = (char *)nfc;
    nfc = NULL;
    status = XI_OK;

done:
    if (bytes != NULL) {
        xi__zeroize(bytes, bytes_len + 1);
    }
    free(bytes);
    if (nfc != NULL && nfc_len >= 0) {
        xi__zeroize(nfc, (size_t)nfc_len + 1);
    }
    utf8proc_free(nfc);
    cp_free(&src);
    cp_free(&mapped);
    cp_free(&lowered);
    cp_free(&normal);
    return status;
}

static xi_status prepare(int username, const char *in, char *out, size_t cap)
{
    char *cur;
    char *next;
    size_t len;
    int pass;
    int ascii;

    if (in == NULL || out == NULL || cap == 0) {
        return XI_EINVAL;
    }
    len = strlen(in);
    if (len >= XI_PRECIS_MAX) {
        return XI_ENOSPC;
    }
    ascii = ascii_prepare(in, len, out, cap, username);
    if (ascii != -1) {
        return (xi_status)ascii;
    }
    cur = (char *)malloc(len + 1);
    if (cur == NULL) {
        return XI_ENOMEM;
    }
    memcpy(cur, in, len + 1);

    for (pass = 0; pass < 4; pass++) {
        xi_status status = prepare_once(username, cur, &next);

        if (status != XI_OK) {
            xi__zeroize(cur, strlen(cur) + 1);
            free(cur);
            return status;
        }
        if (strcmp(cur, next) == 0) {
            size_t n = strlen(next);

            if (n + 1 > cap) {
                xi__zeroize(cur, strlen(cur) + 1);
                free(cur);
                xi__zeroize(next, strlen(next) + 1);
                free(next);
                return XI_ENOSPC;
            }
            memcpy(out, next, n + 1);
            xi__zeroize(cur, strlen(cur) + 1);
            free(cur);
            xi__zeroize(next, strlen(next) + 1);
            free(next);
            return XI_OK;
        }
        xi__zeroize(cur, strlen(cur) + 1);
        free(cur);
        cur = next;
    }
    xi__zeroize(cur, strlen(cur) + 1);
    free(cur);
    return XI_EINVAL;
}

xi_status xi_username_prepare(const char *in, char *out, size_t cap)
{
    return prepare(1, in, out, cap);
}

xi_status xi_opaque_prepare(const char *in, char *out, size_t cap)
{
    return prepare(0, in, out, cap);
}


static int localpart_bad_char(unsigned char c)
{
    return c == '"' || c == '&' || c == '\'' || c == '/' || c == ':' ||
           c == '<' || c == '>' || c == '@';
}

xi_status xi_localpart_prepare(const char *in, char *out, size_t cap)
{
    char tmp[XI_PRECIS_MAX];
    xi_status st;
    size_t n;
    size_t i;

    if (in == NULL || out == NULL || cap == 0) {
        return XI_EINVAL;
    }
    st = xi_username_prepare(in, tmp, sizeof(tmp));
    if (st != XI_OK) {
        return st;
    }
    for (i = 0; tmp[i] != '\0'; i++) {
        if (localpart_bad_char((unsigned char)tmp[i])) {
            xi__zeroize(tmp, sizeof(tmp));
            return XI_EINVAL;
        }
    }
    n = strlen(tmp);
    if (n + 1 > cap) {
        xi__zeroize(tmp, sizeof(tmp));
        return XI_ENOSPC;
    }
    memcpy(out, tmp, n + 1);
    xi__zeroize(tmp, sizeof(tmp));
    return XI_OK;
}

int xi_localpart_valid(const char *in)
{
    char tmp[XI_PRECIS_MAX];
    int ok;

    if (in == NULL) {
        return 0;
    }
    if (xi_localpart_prepare(in, tmp, sizeof(tmp)) != XI_OK) {
        return 0;
    }
    ok = strcmp(tmp, in) == 0;
    xi__zeroize(tmp, sizeof(tmp));
    return ok;
}
