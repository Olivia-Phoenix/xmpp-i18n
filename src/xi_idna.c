#include "xi_internal.h"

#include <stdlib.h>
#include <string.h>

#include "utf8proc.h"
#include "xi_idna_table.h"
#include "xi_precis_table.h"

#define IDNA_INPUT_MAX 4096u
#define IDNA_MAX_LABELS 128u

static int is_mark(uint32_t cp)
{
    int cat = utf8proc_category((utf8proc_int32_t)cp);

    return cat == UTF8PROC_CATEGORY_MN || cat == UTF8PROC_CATEGORY_MC ||
           cat == UTF8PROC_CATEGORY_ME;
}

static int ascii_ldh(uint32_t cp)
{
    return (cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9') || cp == '-';
}

static int validate_ulabel(const xi_cp_buf *label)
{
    size_t i;

    if (label->n == 0) return 0;
    if (!xi__cp_is_nfc(label)) return 0;
    if (is_mark(label->v[0])) return 0;
    if (label->v[0] == '-' || label->v[label->n - 1] == '-') return 0;
    if (label->n >= 4 && label->v[2] == '-' && label->v[3] == '-') return 0;
    for (i = 0; i < label->n; i++) {
        uint32_t cp = label->v[i];
        uint8_t status = xi_idna_status(cp);

        if (cp == '.') return 0;
        if (status != XI_IDNA_VALID && status != XI_IDNA_DEVIATION) return 0;
        if (cp < 0x80 && !ascii_ldh(cp)) return 0;
        if ((cp == 0x200C || cp == 0x200D) &&
            !xi__contextj_ok(label->v, label->n, i)) {
            return 0;
        }
    }
    return 1;
}

static int map_input(const xi_cp_buf *src, xi_cp_buf *dst)
{
    size_t i;

    for (i = 0; i < src->n; i++) {
        uint32_t cp = src->v[i];
        uint8_t status = xi_idna_status(cp);

        if (status == XI_IDNA_VALID || status == XI_IDNA_DEVIATION ||
            status == XI_IDNA_DISALLOWED) {
            if (xi__cp_push(dst, cp) != 0) return 2;
        } else if (status == XI_IDNA_IGNORED) {
            continue;
        } else if (status == XI_IDNA_MAPPED) {
            const xi_idna_map_entry *e = xi_idna_mapping(cp);
            uint8_t j;

            if (e == NULL) return 1;
            for (j = 0; j < e->len; j++) {
                if (xi__cp_push(dst, xi_idna_map_cp(e, j)) != 0) return 2;
            }
        } else {
            return 1;
        }
    }
    return 0;
}

static int starts_xn(const xi_cp_buf *label)
{
    return label->n >= 4 && label->v[0] == 'x' && label->v[1] == 'n' &&
           label->v[2] == '-' && label->v[3] == '-';
}

/* Decode an xn-- label, require an all-ASCII source and exact re-encoding.
 * Returns 0 on success, 1 on invalid input, 2 on allocation failure. */
static int decode_alabel(const xi_cp_buf *label, xi_cp_buf *out)
{
    char suffix[256];
    char reencoded[256];
    uint32_t decoded[256];
    size_t slen = label->n - 4;
    size_t dlen = 0;
    size_t rlen = 0;
    size_t i;
    int rc;
    int all_ascii = 1;

    if (slen == 0 || slen >= sizeof(suffix)) return 1;
    for (i = 0; i < slen; i++) {
        if (label->v[i + 4] >= 0x80) return 1;
        suffix[i] = (char)label->v[i + 4];
    }
    rc = xi__punycode_decode(suffix, slen, decoded, 256, &dlen);
    if (rc != XI_PUNY_OK || dlen == 0 || dlen > 256) return 1;
    for (i = 0; i < dlen; i++) {
        if (decoded[i] >= 0x80) all_ascii = 0;
    }
    if (all_ascii) return 1;
    rc = xi__punycode_encode(decoded, dlen, reencoded, sizeof(reencoded),
                             &rlen);
    if (rc != XI_PUNY_OK || rlen != slen ||
        memcmp(reencoded, suffix, slen) != 0) {
        return 1;
    }
    for (i = 0; i < dlen; i++) {
        if (xi__cp_push(out, decoded[i]) != 0) return 2;
    }
    return 0;
}

static int append_bytes(char *dst, size_t cap, size_t *used,
                        const char *src, size_t n)
{
    if (*used + n + 1 > cap) return 1;
    memcpy(dst + *used, src, n);
    *used += n;
    return 0;
}

/* Returns 0 on success, 1 on invalid domain, 2 when cap is too small. */
static int process_labels(xi_cp_buf *labels, size_t label_count, int ascii,
                          char *out, size_t cap)
{
    char uni[XI_DOMAIN_BUF];
    char asc[254];
    size_t uni_len = 0;
    size_t asc_len = 0;
    int domain_bidi = 0;
    size_t li;
    size_t i;

    for (li = 0; li < label_count; li++) {
        for (i = 0; i < labels[li].n; i++) {
            int b = xi__bidi_class(labels[li].v[i]);

            if (b == UTF8PROC_BIDI_CLASS_R || b == UTF8PROC_BIDI_CLASS_AL ||
                b == UTF8PROC_BIDI_CLASS_AN) {
                domain_bidi = 1;
            }
        }
    }
    if (domain_bidi) {
        for (li = 0; li < label_count; li++) {
            if (!xi__bidi_label_ok(labels[li].v, labels[li].n, 0, 0)) {
                return 1;
            }
        }
    }

    for (li = 0; li < label_count; li++) {
        const xi_cp_buf *label = &labels[li];
        int all_ascii = 1;
        size_t alabel_len = 0;

        if (li > 0) {
            if (append_bytes(uni, sizeof(uni), &uni_len, ".", 1) != 0) return 1;
            if (append_bytes(asc, sizeof(asc), &asc_len, ".", 1) != 0) return 1;
        }
        for (i = 0; i < label->n; i++) {
            if (label->v[i] >= 0x80) all_ascii = 0;
            if (xi__utf8_put_cp(uni, sizeof(uni), &uni_len, label->v[i]) != 0) {
                return 1;
            }
        }
        if (all_ascii) {
            size_t start = asc_len;

            for (i = 0; i < label->n; i++) {
                char c = (char)label->v[i];

                if (append_bytes(asc, sizeof(asc), &asc_len, &c, 1) != 0) {
                    return 1;
                }
            }
            alabel_len = asc_len - start;
        } else {
            char suffix[64];
            size_t suffix_len = 0;
            int rc = xi__punycode_encode(label->v, label->n, suffix,
                                         sizeof(suffix), &suffix_len);

            if (rc != XI_PUNY_OK || suffix_len + 4 > 63) return 1;
            if (append_bytes(asc, sizeof(asc), &asc_len, "xn--", 4) != 0) {
                return 1;
            }
            if (append_bytes(asc, sizeof(asc), &asc_len, suffix,
                             suffix_len) != 0) {
                return 1;
            }
            alabel_len = suffix_len + 4;
        }
        if (alabel_len < 1 || alabel_len > 63) return 1;
    }
    if (uni_len < 1 || uni_len > 1023) return 1;
    if (asc_len < 1 || asc_len > 253) return 1;
    {
        const char *src = ascii ? asc : uni;
        size_t len = ascii ? asc_len : uni_len;

        if (len + 1 > cap) return 2;
        memcpy(out, src, len);
        out[len] = '\0';
    }
    return 0;
}

xi_status xi__domain_uts46(const char *in, int ascii, char *out, size_t cap)
{
    xi_cp_buf src = {0};
    xi_cp_buf mapped = {0};
    xi_cp_buf norm = {0};
    xi_cp_buf cur = {0};
    xi_cp_buf labels[IDNA_MAX_LABELS];
    size_t label_count = 0;
    size_t in_len;
    size_t i;
    xi_status status = XI_EINVAL;

    if (in == NULL || out == NULL || cap == 0) return XI_EINVAL;
    in_len = strlen(in);
    if (in_len == 0 || in_len >= IDNA_INPUT_MAX) return XI_EINVAL;
    memset(labels, 0, sizeof(labels));

    if (xi__utf8_decode(in, in_len, &src) != 0) goto done;
    {
        int rc = map_input(&src, &mapped);
        if (rc != 0) {
            status = rc == 2 ? XI_ENOMEM : XI_EINVAL;
            goto done;
        }
    }
    {
        xi_status nst = xi__cp_nfc(&mapped, &norm);
        if (nst != XI_OK) {
            status = nst;
            goto done;
        }
    }

    for (i = 0; i <= norm.n; i++) {
        if (i == norm.n || norm.v[i] == '.') {
            xi_cp_buf label = {0};
            int rc;

            if (cur.n == 0) goto done;
            if (label_count >= IDNA_MAX_LABELS) goto done;
            if (starts_xn(&cur)) {
                rc = decode_alabel(&cur, &label);
                if (rc != 0) {
                    status = rc == 2 ? XI_ENOMEM : XI_EINVAL;
                    xi__cp_free(&label);
                    goto done;
                }
            } else {
                if (xi__cp_copy(&cur, &label) != 0) {
                    status = XI_ENOMEM;
                    xi__cp_free(&label);
                    goto done;
                }
            }
            xi__cp_free(&cur);
            if (!validate_ulabel(&label)) {
                xi__cp_free(&label);
                goto done;
            }
            labels[label_count++] = label;
            if (i == norm.n) break;
        } else {
            if (xi__cp_push(&cur, norm.v[i]) != 0) {
                status = XI_ENOMEM;
                goto done;
            }
        }
    }
    if (label_count == 0) goto done;
    {
        int rc = process_labels(labels, label_count, ascii, out, cap);

        status = rc == 0 ? XI_OK : (rc == 2 ? XI_ENOSPC : XI_EINVAL);
    }

done:
    for (i = 0; i < label_count; i++) xi__cp_free(&labels[i]);
    xi__cp_free(&cur);
    xi__cp_free(&norm);
    xi__cp_free(&mapped);
    xi__cp_free(&src);
    return status;
}

static xi_status domain_public(const char *in, int ascii, char *out, size_t cap)
{
    char copy[IDNA_INPUT_MAX];
    size_t len;

    if (in == NULL || out == NULL || cap == 0) return XI_EINVAL;
    len = strlen(in);
    if (len >= IDNA_INPUT_MAX) return XI_EINVAL;
    memcpy(copy, in, len + 1);
    if (len > 0 && copy[len - 1] == '.') {
        copy[len - 1] = '\0';
    }
    return xi__domain_uts46(copy, ascii, out, cap);
}

xi_status xi_domain_prepare(const char *in, char *out, size_t cap)
{
    return domain_public(in, 0, out, cap);
}

xi_status xi_domain_to_ascii(const char *in, char *out, size_t cap)
{
    return domain_public(in, 1, out, cap);
}

xi_status xi_domain_equal(const char *a, const char *b, int *equal)
{
    char ca[XI_DOMAIN_BUF];
    char cb[XI_DOMAIN_BUF];
    xi_status st;

    if (equal != NULL) *equal = 0;
    if (a == NULL || b == NULL || equal == NULL) return XI_EINVAL;
    st = xi_domain_to_ascii(a, ca, sizeof(ca));
    if (st != XI_OK) return st;
    st = xi_domain_to_ascii(b, cb, sizeof(cb));
    if (st != XI_OK) return st;
    *equal = strcmp(ca, cb) == 0 ? 1 : 0;
    return XI_OK;
}
