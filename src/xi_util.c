#include "xi_internal.h"

void xi__zeroize(void *p, size_t n)
{
    volatile unsigned char *v = (volatile unsigned char *)p;

    while (n > 0) {
        *v++ = 0;
        n--;
    }
}
