#include "xi_internal.h"

#include "utf8proc.h"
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
