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

/* RFC 7622 native domain form: UTS #46 Nontransitional mapping (STD3 rules,
 * hyphen/Bidi/joiner checks, DNS lengths) and IDNA2008 validation. Returns
 * canonical U-labels (NR-LDH or U-label labels, never A-labels); at most one
 * final '.' is stripped. IP literals are rejected. Returns XI_OK, XI_EINVAL,
 * XI_ENOSPC or XI_ENOMEM. */
xi_status xi_domain_prepare(const char *in, char *out, size_t cap);

/* DNS/TLS form of the same processing: canonical lowercase A-labels. */
xi_status xi_domain_to_ascii(const char *in, char *out, size_t cap);

/* Canonicalizes both sides to ASCII form and compares. Sets *equal to 0 or 1;
 * returns XI_EINVAL if either input is invalid (with *equal = 0). */
xi_status xi_domain_equal(const char *a, const char *b, int *equal);

/* Prepares a bare JID: exactly one '@', non-empty localpart and domain, no
 * '/'. The localpart uses xi_localpart_prepare; the domain uses
 * xi_domain_prepare. Any output pointer may be NULL; a non-NULL output that
 * is too small yields XI_ENOSPC. */
xi_status xi_jid_prepare(const char *jid,
                         char *jid_out, size_t jid_cap,
                         char *localpart_out, size_t localpart_cap,
                         char *domain_out, size_t domain_cap);

#ifdef __cplusplus
}
#endif

#endif
