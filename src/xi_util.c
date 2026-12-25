#include "xi_internal.h"

#include "xmpp_i18n.h"

const char *xi_version(void)
{
    return "0.1.0";
}

const char *xi_unicode_version(void)
{
    return XI_UNICODE_VERSION;
}

void xi__zeroize(void *p, size_t n)
{
    volatile unsigned char *v = (volatile unsigned char *)p;

    while (n > 0) {
        *v++ = 0;
        n--;
    }
}
