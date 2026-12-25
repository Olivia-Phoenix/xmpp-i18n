#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xmpp_i18n.h"

static void check_pair(const char *in, const char *unicode, const char *ascii)
{
    char out[XI_DOMAIN_BUF];
    char again[XI_DOMAIN_BUF];
    xi_status st;

    st = xi_domain_prepare(in, out, sizeof(out));
    if (st != XI_OK || strcmp(out, unicode) != 0) {
        fprintf(stderr, "prepare [%s] -> [%s] st=%d want [%s]\n", in, out,
                (int)st, unicode);
    }
    assert(st == XI_OK);
    assert(strcmp(out, unicode) == 0);

    st = xi_domain_prepare(out, again, sizeof(again));
    assert(st == XI_OK);
    assert(strcmp(again, out) == 0);

    st = xi_domain_to_ascii(in, out, sizeof(out));
    if (st != XI_OK || strcmp(out, ascii) != 0) {
        fprintf(stderr, "ascii [%s] -> [%s] st=%d want [%s]\n", in, out,
                (int)st, ascii);
    }
    assert(st == XI_OK);
    assert(strcmp(out, ascii) == 0);

    st = xi_domain_to_ascii(out, again, sizeof(again));
    assert(st == XI_OK);
    assert(strcmp(again, out) == 0);

    st = xi_domain_prepare(out, again, sizeof(again));
    assert(st == XI_OK);
    assert(strcmp(again, unicode) == 0);
}

static void check_valid(const char *in)
{
    char uni[XI_DOMAIN_BUF];
    char asc[XI_DOMAIN_BUF];
    char again[XI_DOMAIN_BUF];
    xi_status st;

    st = xi_domain_prepare(in, uni, sizeof(uni));
    assert(st == XI_OK);
    st = xi_domain_to_ascii(in, asc, sizeof(asc));
    assert(st == XI_OK);
    st = xi_domain_prepare(uni, again, sizeof(again));
    assert(st == XI_OK && strcmp(again, uni) == 0);
    st = xi_domain_to_ascii(asc, again, sizeof(again));
    assert(st == XI_OK && strcmp(again, asc) == 0);
    st = xi_domain_prepare(asc, again, sizeof(again));
    assert(st == XI_OK && strcmp(again, uni) == 0);
}

static void check_bad(const char *in)
{
    char out[XI_DOMAIN_BUF];
    xi_status st;

    st = xi_domain_prepare(in, out, sizeof(out));
    if (st != XI_EINVAL) {
        fprintf(stderr, "prepare [%s] should fail, st=%d -> [%s]\n", in,
                (int)st, out);
    }
    assert(st == XI_EINVAL);
    st = xi_domain_to_ascii(in, out, sizeof(out));
    if (st != XI_EINVAL) {
        fprintf(stderr, "ascii [%s] should fail, st=%d -> [%s]\n", in,
                (int)st, out);
    }
    assert(st == XI_EINVAL);
}

static void test_basic(void)
{
    char out[16];
    char big[5001];
    char label63[64];
    char domain254[256];
    size_t pos;

    check_pair("Example.COM.", "example.com", "example.com");
    check_pair("B\xC3\x9C" "CHER.Example", "b\xC3\xBC" "cher.example",
               "xn--bcher-kva.example");
    check_pair("bu\xCC\x88" "cher.example", "b\xC3\xBC" "cher.example",
               "xn--bcher-kva.example");
    check_pair("XN--BCHER-KVA.EXAMPLE", "b\xC3\xBC" "cher.example",
               "xn--bcher-kva.example");
    check_pair("xn--bcher-kva.de", "b\xC3\xBC" "cher.de", "xn--bcher-kva.de");
    check_pair("b\xC3\xBC" "cher.de", "b\xC3\xBC" "cher.de", "xn--bcher-kva.de");
    check_pair("xn--bcher-kva.example", "b\xC3\xBC" "cher.example",
               "xn--bcher-kva.example");
    check_pair("fa\xC3\x9F.de", "fa\xC3\x9F.de", "xn--fa-hia.de");
    check_pair("fass.de", "fass.de", "fass.de");
    check_pair("\xEF\xBC\xA1\xEF\xBC\xA2\xEF\xBC\xA3\xE3\x80\x82" "com",
               "abc.com", "abc.com");
    check_pair("ex\xC2\xAD" "ample.com", "example.com", "example.com");
    check_pair("\xD9\x85\xD8\xAB\xD8\xA7\xD9\x84."
               "\xD8\xA5\xD8\xAE\xD8\xAA\xD8\xA8\xD8\xA7\xD8\xB1",
               "\xD9\x85\xD8\xAB\xD8\xA7\xD9\x84."
               "\xD8\xA5\xD8\xAE\xD8\xAA\xD8\xA8\xD8\xA7\xD8\xB1",
               "xn--mgbh0fb.xn--kgbechtv");
    check_pair("123.example.com", "123.example.com", "123.example.com");

    check_valid("\xE0\xA4\x95\xE0\xA5\x8D\xE2\x80\x8D\xE0\xA4\xB7.example");
    check_valid("\xE0\xA4\x95\xE0\xA5\x8D\xE2\x80\x8C\xE0\xA4\xB7.example");

    memset(label63, 'a', 63);
    label63[63] = '\0';
    check_valid(label63);

    check_bad(".");
    check_bad("example.com..");
    check_bad("a..b");
    check_bad(".example");
    check_bad("");
    check_bad("\xC3");
    check_bad("a_b.example");
    check_bad("a/b.example");
    check_bad("a@b.example");
    check_bad("a!b.example");
    check_bad("a b.example");
    check_bad("xn--a.example");
    check_bad("xn--bcher-kva-.example");
    check_bad("xn--.example");
    check_bad("-a.example");
    check_bad("a-.example");
    check_bad("ab--cd.example");
    check_bad("\xCC\x81" "a.example");
    check_bad("[::1]");
    check_bad("a\xE2\x80\x8D" "b.example");
    check_bad("a\xE2\x80\x8C" "b.example");
    check_bad("a\xD7\x90.example");
    check_bad("\xD7\x90" "a.example");
    check_bad("\xD7\x90" "1\xD9\xA1.example");
    check_bad("123.\xD7\x90.example");

    memset(big, 'a', sizeof(big) - 1);
    big[sizeof(big) - 1] = '\0';
    check_bad(big);

    {
        char label64[65];
        memset(label64, 'a', 64);
        label64[64] = '\0';
        check_bad(label64);
    }

    pos = 0;
    memset(domain254, 'a', 63);
    pos = 63;
    domain254[pos++] = '.';
    memset(domain254 + pos, 'a', 63);
    pos += 63;
    domain254[pos++] = '.';
    memset(domain254 + pos, 'a', 63);
    pos += 63;
    domain254[pos++] = '.';
    memset(domain254 + pos, 'a', 62);
    pos += 62;
    domain254[pos] = '\0';
    assert(strlen(domain254) == 254);
    check_bad(domain254);

    assert(xi_domain_prepare("b\xC3\xBC" "cher.de", out, 8) == XI_ENOSPC);
    assert(xi_domain_to_ascii("b\xC3\xBC" "cher.de", out, 8) == XI_ENOSPC);
    assert(xi_domain_prepare(NULL, out, sizeof(out)) == XI_EINVAL);
    assert(xi_domain_to_ascii(NULL, out, sizeof(out)) == XI_EINVAL);
    assert(xi_domain_prepare("example.com", out, 0) == XI_EINVAL);
    assert(xi_domain_prepare("example.com", NULL, sizeof(out)) == XI_EINVAL);
}

static void test_equality(void)
{
    int eq = 7;

    assert(xi_domain_equal("B\xC3\x9C" "CHER.Example",
                           "xn--bcher-kva.example", &eq) == XI_OK);
    assert(eq == 1);
    assert(xi_domain_equal("fa\xC3\x9F.de", "fass.de", &eq) == XI_OK);
    assert(eq == 0);
    assert(xi_domain_equal("Example.COM.", "example.com", &eq) == XI_OK);
    assert(eq == 1);
    eq = 7;
    assert(xi_domain_equal("a_b.example", "example.com", &eq) == XI_EINVAL);
    assert(eq == 0);
    assert(xi_domain_equal("example.com", "example.com", NULL) == XI_EINVAL);
}

int main(void)
{
    test_basic();
    test_equality();
    puts("xi_idna ok");
    return 0;
}
