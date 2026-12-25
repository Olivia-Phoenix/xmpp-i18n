#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "xi_internal.h"

typedef struct {
    const char *source;
    const char *unicode;
    unsigned char unicode_ok;
    const char *ascii;
    unsigned char ascii_ok;
} xi_idna_vector;

#include "idna_vectors.inc"

int main(void)
{
    char uni[XI_DOMAIN_BUF];
    char asc[XI_DOMAIN_BUF];
    char again[XI_DOMAIN_BUF];
    size_t count = sizeof(xi_idna_vectors) / sizeof(xi_idna_vectors[0]);
    size_t failures = 0;
    size_t i;

    assert(count > 1000);
    for (i = 0; i < count; i++) {
        const xi_idna_vector *v = &xi_idna_vectors[i];
        xi_status st_uni = xi__domain_uts46(v->source, 0, uni, sizeof(uni));
        xi_status st_asc = xi__domain_uts46(v->source, 1, asc, sizeof(asc));

        if (v->ascii_ok) {
            if (!v->unicode_ok || st_uni != XI_OK ||
                strcmp(uni, v->unicode) != 0) {
                if (failures < 20) {
                    fprintf(stderr,
                            "unicode vector %zu [%s]: st=%d got [%s] want [%s]\n",
                            i, v->source, (int)st_uni,
                            st_uni == XI_OK ? uni : "", v->unicode);
                }
                failures++;
            } else {
                xi_status st2 = xi__domain_uts46(uni, 0, again, sizeof(again));

                if (st2 != XI_OK || strcmp(again, uni) != 0) {
                    if (failures < 20) {
                        fprintf(stderr,
                                "unicode idempotence vector %zu [%s]: st=%d got [%s]\n",
                                i, v->source, (int)st2,
                                st2 == XI_OK ? again : "");
                    }
                    failures++;
                }
            }
            if (st_asc != XI_OK || strcmp(asc, v->ascii) != 0) {
                if (failures < 20) {
                    fprintf(stderr,
                            "ascii vector %zu [%s]: st=%d got [%s] want [%s]\n",
                            i, v->source, (int)st_asc,
                            st_asc == XI_OK ? asc : "", v->ascii);
                }
                failures++;
            } else {
                xi_status st2 = xi__domain_uts46(asc, 1, again, sizeof(again));

                if (st2 != XI_OK || strcmp(again, asc) != 0) {
                    if (failures < 20) {
                        fprintf(stderr,
                                "ascii idempotence vector %zu [%s]: st=%d got [%s]\n",
                                i, v->source, (int)st2,
                                st2 == XI_OK ? again : "");
                    }
                    failures++;
                }
            }
        } else {
            /* ToASCII with VerifyDnsLength is authoritative for the domain
             * API. ToUnicode alone accepts length-exempt strings (for example
             * a 64-character label or a trailing root dot); our RFC 7622
             * domain core deliberately rejects those in both forms. */
            if (st_asc == XI_OK) {
                if (failures < 20) {
                    fprintf(stderr,
                            "ascii vector %zu [%s]: expected error, got [%s]\n",
                            i, v->source, asc);
                }
                failures++;
            }
            if (st_uni == XI_OK) {
                if (failures < 20) {
                    fprintf(stderr,
                            "unicode vector %zu [%s]: expected DNS-length error, got [%s]\n",
                            i, v->source, uni);
                }
                failures++;
            }
        }
    }
    if (failures != 0) {
        fprintf(stderr, "%zu conformance failures out of %zu vectors\n",
                failures, count);
        return 1;
    }
    printf("xi_idna_conformance ok (%zu vectors)\n", count);
    return 0;
}
