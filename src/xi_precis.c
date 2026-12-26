#include "xmpp_i18n.h"
#include "xi_internal.h"

#include <stdlib.h>
#include <string.h>

#include "utf8proc.h"
#include "xi_precis_table.h"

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
        return xi__contextj_ok(v, n, i);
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

static int append_width_mapped(xi_cp_buf *out, uint32_t cp)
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
            if (xi__cp_push(out, (uint32_t)tmp[i]) != 0) {
                return -1;
            }
        }
        return 0;
    }
    return xi__cp_push(out, cp);
}

static int append_lower(xi_cp_buf *out, uint32_t cp)
{
    uint32_t mapped[3];
    int n = xi_precis_lower_override(cp, mapped);

    if (n > 0) {
        int i;

        for (i = 0; i < n; i++) {
            if (xi__cp_push(out, mapped[i]) != 0) {
                return -1;
            }
        }
        return 0;
    }
    return xi__cp_push(out, (uint32_t)utf8proc_tolower((utf8proc_int32_t)cp));
}

static xi_status prepare_once(int username, const char *in, char **out)
{
    xi_cp_buf src = {0};
    xi_cp_buf mapped = {0};
    xi_cp_buf lowered = {0};
    xi_cp_buf normal = {0};
    xi_status status = XI_EINVAL;
    size_t ignored_len = 0;
    size_t i;

    if (xi__utf8_decode(in, strlen(in), &src) != 0) {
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
                if (xi__cp_push(&mapped, cp) != 0) {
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
            if (xi__cp_push(&mapped, cp) != 0) {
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
            if (xi__cp_push(&lowered, mapped.v[i]) != 0) {
                goto done;
            }
        }
    }
    if (lowered.n == 0) {
        goto done;
    }
    {
        xi_status nst = xi__cp_nfc(&lowered, &normal);

        if (nst != XI_OK) {
            status = nst;
            goto done;
        }
    }
    if (normal.n == 0) {
        goto done;
    }
    if (username && !xi__bidi_label_ok(normal.v, normal.n, 1, 1)) {
        goto done;
    }
    if (xi__utf8_encode_alloc(&normal, out, &ignored_len) != 0) {
        status = XI_ENOMEM;
        goto done;
    }
    status = XI_OK;

done:
    xi__cp_free(&src);
    xi__cp_free(&mapped);
    xi__cp_free(&lowered);
    xi__cp_free(&normal);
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
