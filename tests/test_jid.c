#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "xmpp_i18n.h"

static void expect_jid(const char *in, const char *jid_want,
                       const char *local_want, const char *domain_want)
{
    char jid[XI_JID_BUF];
    char local[XI_PRECIS_MAX];
    char domain[XI_DOMAIN_BUF];
    xi_status st = xi_jid_prepare(in, jid, sizeof(jid), local, sizeof(local),
                                  domain, sizeof(domain));

    if (st != XI_OK || strcmp(jid, jid_want) != 0 ||
        strcmp(local, local_want) != 0 || strcmp(domain, domain_want) != 0) {
        fprintf(stderr, "jid [%s] -> [%s] local [%s] domain [%s] st=%d\n", in,
                jid, local, domain, (int)st);
    }
    assert(st == XI_OK);
    assert(strcmp(jid, jid_want) == 0);
    assert(strcmp(local, local_want) == 0);
    assert(strcmp(domain, domain_want) == 0);
}

static void expect_bad(const char *in)
{
    char jid[XI_JID_BUF];
    xi_status st = xi_jid_prepare(in, jid, sizeof(jid), NULL, 0, NULL, 0);

    if (st != XI_EINVAL) {
        fprintf(stderr, "jid [%s] should fail, st=%d -> [%s]\n", in,
                (int)st, jid);
    }
    assert(st == XI_EINVAL);
}

static void test_jid(void)
{
    char jid[XI_JID_BUF];
    char local[XI_PRECIS_MAX];
    char domain[XI_DOMAIN_BUF];

    expect_jid("Alice@B\xC3\x9C" "CHER.Example",
               "alice@b\xC3\xBC" "cher.example", "alice",
               "b\xC3\xBC" "cher.example");
    expect_jid("alice@xn--bcher-kva.example",
               "alice@b\xC3\xBC" "cher.example", "alice",
               "b\xC3\xBC" "cher.example");
    expect_jid("alice@b\xC3\xBC" "cher.example",
               "alice@b\xC3\xBC" "cher.example", "alice",
               "b\xC3\xBC" "cher.example");
    expect_jid("foo bar@example.com", "foo bar@example.com", "foo bar",
               "example.com");

    assert(xi_jid_prepare("alice@example.com", NULL, 0, NULL, 0, NULL, 0) ==
           XI_OK);
    assert(xi_jid_prepare("alice@example.com", jid, sizeof(jid), NULL, 0,
                          NULL, 0) == XI_OK);
    assert(strcmp(jid, "alice@example.com") == 0);
    assert(xi_jid_prepare("alice@example.com", NULL, 0, local, sizeof(local),
                          domain, sizeof(domain)) == XI_OK);
    assert(strcmp(local, "alice") == 0);
    assert(strcmp(domain, "example.com") == 0);

    expect_bad("@d.example");
    expect_bad("alice@");
    expect_bad("a@b@c.example");
    expect_bad("alice.example");
    expect_bad("alice@d.example/phone");
    expect_bad("a&b@d.example");
    expect_bad("alice@-bad.example");
    expect_bad("alice@a_b.example");
    expect_bad("");
    expect_bad(NULL);

    assert(xi_jid_prepare("alice@example.com", jid, 5, NULL, 0, NULL, 0) ==
           XI_ENOSPC);
    assert(xi_jid_prepare("alice@example.com", NULL, 0, local, 3, NULL, 0) ==
           XI_ENOSPC);
    assert(xi_jid_prepare("alice@example.com", NULL, 0, NULL, 0, domain, 5) ==
           XI_ENOSPC);
}

int main(void)
{
    test_jid();
    puts("xi_jid ok");
    return 0;
}
