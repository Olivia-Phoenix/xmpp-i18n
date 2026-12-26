#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "xmpp_i18n.h"

static void expect_valid(const char *s, size_t n)
{
    assert(xi_utf8_valid(s, n) == 1);
}

static void expect_invalid(const char *s, size_t n)
{
    assert(xi_utf8_valid(s, n) == 0);
}

static void test_valid(void)
{
    expect_valid("", 0);
    expect_valid(NULL, 0);
    expect_valid("abc", 3);
    expect_valid("\x00", 1);
    expect_valid("\xC2\x80", 2);
    expect_valid("\xDF\xBF", 2);
    expect_valid("\xE0\xA0\x80", 3);
    expect_valid("\xED\x9F\xBF", 3);
    expect_valid("\xEE\x80\x80", 3);
    expect_valid("\xEF\xBF\xBD", 3);
    expect_valid("\xF0\x90\x80\x80", 4);
    expect_valid("\xF4\x8F\xBF\xBF", 4);
}

static void test_invalid(void)
{
    expect_invalid(NULL, 1);
    expect_invalid("\x80", 1);
    expect_invalid("\xBF", 1);
    expect_invalid("\xC0\x80", 2);
    expect_invalid("\xC1\xBF", 2);
    expect_invalid("\xC2", 1);
    expect_invalid("\xC2\x20", 2);
    expect_invalid("\xE0\x9F\xBF", 3);
    expect_invalid("\xED\xA0\x80", 3);
    expect_invalid("\xED\xBF\xBF", 3);
    expect_invalid("\xEF\xBF", 2);
    expect_invalid("\xF0\x8F\xBF\xBF", 4);
    expect_invalid("\xF4\x90\x80\x80", 4);
    expect_invalid("\xF5\x80\x80\x80", 4);
    expect_invalid("\xFF", 1);
    expect_invalid("\xF0\x90\x80", 3);
}

static void test_next(void)
{
    size_t used = 0;
    uint32_t cp = 0;

    assert(xi_utf8_next("A", 1, &used, &cp) == 1 && used == 1 && cp == 'A');
    assert(xi_utf8_next("A", 0, &used, &cp) == 0);
    assert(xi_utf8_next(NULL, 1, &used, &cp) == 0);
    assert(xi_utf8_next("\xC3\xA9x", 3, &used, &cp) == 1 && used == 2 &&
           cp == 0xE9);
    assert(xi_utf8_next("\xF0\x9F\x98\x80", 4, &used, &cp) == 1 &&
           used == 4 && cp == 0x1F600);
    assert(xi_utf8_next("\x00", 1, &used, &cp) == 1 && used == 1 && cp == 0);
    assert(xi_utf8_next("A", 1, NULL, NULL) == 1);
    assert(xi_utf8_next("\xED\xA0\x80", 3, &used, &cp) == 0);
    assert(xi_utf8_next("\xC2", 1, &used, &cp) == 0);
}

int main(void)
{
    test_valid();
    test_invalid();
    test_next();
    puts("utf8 ok");
    return 0;
}
