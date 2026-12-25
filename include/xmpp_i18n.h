#ifndef XMPP_I18N_H
#define XMPP_I18N_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define XI_UNICODE_VERSION "18.0.0"
#define XI_PRECIS_MAX 1024
#define XI_DOMAIN_BUF 1024
#define XI_JID_BUF 2050

typedef enum {
    XI_OK = 0,
    XI_EINVAL,
    XI_ENOSPC,
    XI_ENOMEM
} xi_status;

const char *xi_version(void);
const char *xi_unicode_version(void);

/* RFC 8265 UsernameCaseMapped (width mapping, IdentifierClass, lowercase,
 * NFC, Bidi, single internal spaces). Returns XI_OK, XI_EINVAL for NULL,
 * empty, invalid UTF-8 or disallowed input, XI_ENOSPC when cap is too small,
 * or XI_ENOMEM. */
xi_status xi_username_prepare(const char *in, char *out, size_t cap);

/* RFC 8265 OpaqueString (other Zs mapped to U+0020, FreeformClass, NFC).
 * Passwords and XMPP resourceparts use this profile. Same status contract as
 * xi_username_prepare. */
xi_status xi_opaque_prepare(const char *in, char *out, size_t cap);

/* UsernameCaseMapped followed by the RFC 7622 section 3.3.1 XMPP localpart
 * exclusions (" & ' / : < > @), applied after mapping. */
xi_status xi_localpart_prepare(const char *in, char *out, size_t cap);

/* Returns 1 only when in is already canonical and valid for an XMPP
 * localpart (preparation succeeds and reproduces in exactly). */
int xi_localpart_valid(const char *in);

#ifdef __cplusplus
}
#endif

#endif
