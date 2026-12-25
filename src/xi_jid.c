#include "xmpp_i18n.h"

#include <string.h>

xi_status xi_jid_prepare(const char *jid,
                         char *jid_out, size_t jid_cap,
                         char *localpart_out, size_t localpart_cap,
                         char *domain_out, size_t domain_cap)
{
    char local[XI_PRECIS_MAX];
    char domain[XI_DOMAIN_BUF];
    char full[XI_JID_BUF];
    const char *at;
    size_t local_len;
    size_t domain_len;
    size_t full_len;
    xi_status st;

    if (jid == NULL) return XI_EINVAL;
    at = strchr(jid, '@');
    if (at == NULL || at == jid || at[1] == '\0' ||
        strchr(at + 1, '@') != NULL || strchr(jid, '/') != NULL) {
        return XI_EINVAL;
    }
    local_len = (size_t)(at - jid);
    domain_len = strlen(at + 1);
    if (local_len + 1 + domain_len >= sizeof(full)) return XI_EINVAL;

    /* Prepare a bounded copy of the localpart alone. */
    {
        char part[XI_PRECIS_MAX];

        if (local_len >= sizeof(part)) return XI_EINVAL;
        memcpy(part, jid, local_len);
        part[local_len] = '\0';
        st = xi_localpart_prepare(part, local, sizeof(local));
        if (st != XI_OK) return st;
    }
    st = xi_domain_prepare(at + 1, domain, sizeof(domain));
    if (st != XI_OK) return st;

    local_len = strlen(local);
    domain_len = strlen(domain);
    full_len = local_len + 1 + domain_len;
    if (full_len >= sizeof(full)) return XI_EINVAL;
    memcpy(full, local, local_len);
    full[local_len] = '@';
    memcpy(full + local_len + 1, domain, domain_len);
    full[full_len] = '\0';

    if (localpart_out != NULL) {
        if (local_len + 1 > localpart_cap) return XI_ENOSPC;
        memcpy(localpart_out, local, local_len + 1);
    }
    if (domain_out != NULL) {
        if (domain_len + 1 > domain_cap) return XI_ENOSPC;
        memcpy(domain_out, domain, domain_len + 1);
    }
    if (jid_out != NULL) {
        if (full_len + 1 > jid_cap) return XI_ENOSPC;
        memcpy(jid_out, full, full_len + 1);
    }
    return XI_OK;
}
