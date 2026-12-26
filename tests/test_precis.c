#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "xmpp_i18n.h"

static void expect_user(const char *in, const char *want)
{
    char out[256] = {0};
    xi_status st = xi_username_prepare(in, out, sizeof(out));

    if (st != XI_OK || strcmp(out, want) != 0) {
        fprintf(stderr, "user [%s] -> [%s] st=%d want [%s]\n", in, out, st,
                want);
    }
    assert(st == XI_OK);
    assert(strcmp(out, want) == 0);
}

static void expect_pass(const char *in, const char *want)
{
    char out[256] = {0};
    xi_status st = xi_opaque_prepare(in, out, sizeof(out));

    if (st != XI_OK || strcmp(out, want) != 0) {
        fprintf(stderr, "password [%s] -> [%s] st=%d want [%s]\n", in, out, st,
                want);
    }
    assert(st == XI_OK);
    assert(strcmp(out, want) == 0);
}

static void expect_bad_user(const char *in)
{
    char out[256] = {0};
    xi_status st = xi_username_prepare(in, out, sizeof(out));

    if (st != XI_EINVAL) {
        fprintf(stderr, "user [%s] should fail, st=%d -> [%s]\n", in,
                (int)st, out);
    }
    assert(st == XI_EINVAL);
}

static void expect_bad_pass(const char *in)
{
    char out[256] = {0};
    xi_status st = xi_opaque_prepare(in, out, sizeof(out));

    if (st != XI_EINVAL) {
        fprintf(stderr, "password [%s] should fail, st=%d -> [%s]\n", in,
                (int)st, out);
    }
    assert(st == XI_EINVAL);
}

static void expect_localpart(const char *in, const char *want)
{
    char out[256] = {0};
    xi_status st = xi_localpart_prepare(in, out, sizeof(out));

    if (st != XI_OK || strcmp(out, want) != 0) {
        fprintf(stderr, "localpart [%s] -> [%s] st=%d want [%s]\n", in, out,
                st, want);
    }
    assert(st == XI_OK);
    assert(strcmp(out, want) == 0);
}

static void expect_bad_localpart(const char *in)
{
    char out[256] = {0};
    xi_status st = xi_localpart_prepare(in, out, sizeof(out));

    if (st != XI_EINVAL) {
        fprintf(stderr, "localpart [%s] should fail, st=%d -> [%s]\n", in,
                (int)st, out);
    }
    assert(st == XI_EINVAL);
}

static void test_ascii(void)
{
    char out[16];

    expect_user("Alice", "alice");
    expect_user("juliet@example.com", "juliet@example.com");
    expect_user("first-last", "first-last");
    expect_user("user_name", "user_name");
    expect_user("foo bar", "foo bar");
    expect_user("A b", "a b");
    expect_pass("Alice", "Alice");
    expect_pass("correct horse battery staple",
                "correct horse battery staple");
    assert(xi_username_prepare("alice", out, 1) == XI_ENOSPC);
    assert(xi_username_prepare(NULL, out, sizeof(out)) == XI_EINVAL);
    assert(xi_opaque_prepare(NULL, out, sizeof(out)) == XI_EINVAL);
    assert(xi_username_prepare("alice", NULL, sizeof(out)) == XI_EINVAL);
    assert(xi_username_prepare("alice", out, 0) == XI_EINVAL);
    assert(strcmp(xi_version(), "0.1.0") == 0);
    assert(strcmp(xi_unicode_version(), "18.0.0") == 0);
}

static void test_spaces(void)
{
    expect_bad_user(" foo");
    expect_bad_user("foo ");
    expect_bad_user("foo  bar");
    expect_bad_user("foo\tbar");
    expect_bad_user("");
    expect_bad_pass("my\tcat");
    expect_bad_pass("");
}

static void test_non_ascii(void)
{
    expect_user("\xC3\x9Cser", "\xC3\xBCser");
    expect_user("\xC3\xA9", "\xC3\xA9");
    expect_user("e\xCC\x81", "\xC3\xA9");
    expect_user("\xEF\xBC\xA1", "a");
    expect_user("\xCE\xA3", "\xCF\x83");
    expect_user("\xCF\x82", "\xCF\x82");
    expect_user("fu\xC3\x9F" "ball", "fu\xC3\x9F" "ball");
    expect_user("\xCF\x80", "\xCF\x80");
    expect_pass("\xCF\x80\xC3\x9F\xC3\xA5",
                "\xCF\x80\xC3\x9F\xC3\xA5");
    expect_pass("Jack of \xE2\x99\xA6s", "Jack of \xE2\x99\xA6s");
    expect_pass("foo\xE1\x9A\x80" "bar", "foo bar");
    expect_user("l\xC2\xB7" "l", "l\xC2\xB7" "l");
    expect_bad_user("a\xC2\xB7" "b");
    expect_bad_pass("a\xC2\xB7" "b");
    expect_pass("l\xC2\xB7" "l", "l\xC2\xB7" "l");
}

static void test_invalid(void)
{
    expect_bad_user("\xE2\x88\x9E");
    expect_bad_user("\xE2\x85\xA3");
    expect_bad_user("\xC3");
    expect_bad_pass("\xC3");
    expect_bad_user("\xE2\x80\x8D");
}

static void test_bidi(void)
{
    expect_user("\xD7\x90\xD7\x91", "\xD7\x90\xD7\x91");
    expect_user("\xD7\x90 \xD7\x91", "\xD7\x90 \xD7\x91");
    expect_bad_user("a\xD7\x90");
    expect_bad_user("\xD7\x90" "a");
}

static void test_idempotent(void)
{
    char first[128];
    char second[128];

    assert(xi_username_prepare("St\xC3\x9C" "ser", first,
                               sizeof(first)) == XI_OK);
    assert(xi_username_prepare(first, second, sizeof(second)) == XI_OK);
    assert(strcmp(first, second) == 0);
    assert(xi_opaque_prepare("\xCF\x80", first, sizeof(first)) == XI_OK);
    assert(xi_opaque_prepare(first, second, sizeof(second)) == XI_OK);
    assert(strcmp(first, second) == 0);
}

static void test_localpart(void)
{
    expect_localpart("Alice", "alice");
    expect_localpart("foo bar", "foo bar");
    expect_localpart("first-last", "first-last");
    expect_bad_localpart("juliet@example.com");
    expect_bad_localpart("a\"b");
    expect_bad_localpart("a&b");
    expect_bad_localpart("a'b");
    expect_bad_localpart("a/b");
    expect_bad_localpart("a:b");
    expect_bad_localpart("a<b");
    expect_bad_localpart("a>b");
    expect_bad_localpart("\xEF\xBC\xA0");
    assert(xi_localpart_valid("alice") == 1);
    assert(xi_localpart_valid("Alice") == 0);
    assert(xi_localpart_valid("a&b") == 0);
    assert(xi_localpart_valid("alice@example.com") == 0);
    assert(xi_localpart_valid(NULL) == 0);
    {
        char out[16];

        assert(xi_localpart_prepare("alice", NULL, sizeof(out)) == XI_EINVAL);
        assert(xi_localpart_prepare("alice", out, 0) == XI_EINVAL);
        assert(xi_localpart_prepare(NULL, out, sizeof(out)) == XI_EINVAL);
        assert(xi_localpart_prepare("alice", out, 1) == XI_ENOSPC);
    }
}

int main(void)
{
    test_ascii();
    test_spaces();
    test_non_ascii();
    test_invalid();
    test_bidi();
    test_idempotent();
    test_localpart();
    puts("xi_precis ok");
    return 0;
}
