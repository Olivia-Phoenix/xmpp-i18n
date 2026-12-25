#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "xi_internal.h"

static void expect_encode(const uint32_t *in, size_t n, const char *want)
{
    char out[256];
    size_t out_len = 0;
    int rc = xi__punycode_encode(in, n, out, sizeof(out), &out_len);

    assert(rc == XI_PUNY_OK);
    assert(out_len == strlen(want));
    assert(memcmp(out, want, out_len) == 0);
}

static void expect_decode(const char *in, const uint32_t *want, size_t n)
{
    uint32_t out[256];
    size_t out_len = 0;
    int rc = xi__punycode_decode(in, strlen(in), out, 256, &out_len);

    if (rc != XI_PUNY_OK || out_len != n ||
        memcmp(out, want, n * sizeof(*want)) != 0) {
        size_t i;
        fprintf(stderr, "decode [%s] rc=%d len=%zu want %zu\n", in, rc,
                out_len, n);
        for (i = 0; i < out_len; i++) {
            fprintf(stderr, " got[%zu]=U+%04X", i, (unsigned)out[i]);
        }
        fprintf(stderr, "\n");
    }
    assert(rc == XI_PUNY_OK);
    assert(out_len == n);
    assert(memcmp(out, want, n * sizeof(*want)) == 0);
}

static void test_bucher(void)
{
    static const uint32_t cps[] = {0x0062, 0x00FC, 0x0063, 0x0068, 0x0065,
                                   0x0072};
    static const uint32_t upper_basic[] = {0x0042, 0x00FC, 0x0043, 0x0048,
                                           0x0045, 0x0052};

    expect_encode(cps, 6, "bcher-kva");
    expect_decode("bcher-kva", cps, 6);
    expect_decode("BCHER-KVA", upper_basic, 6);
}

static void test_rfc3492(void)
{
    static const uint32_t arabic[] = {
        0x0644, 0x064A, 0x0647, 0x0645, 0x0627, 0x0628, 0x062A, 0x0643, 0x0644,
        0x0645, 0x0648, 0x0634, 0x0639, 0x0631, 0x0628, 0x064A, 0x061F
    };
    static const uint32_t chinese[] = {
        0x4ED6, 0x4EEC, 0x4E3A, 0x4EC0, 0x4E48, 0x4E0D, 0x8BF4, 0x4E2D, 0x6587
    };
    static const uint32_t hebrew[] = {
        0x05DC, 0x05DE, 0x05D4, 0x05D4, 0x05DD, 0x05E4, 0x05E9, 0x05D5,
        0x05D8, 0x05DC, 0x05D0, 0x05DE, 0x05D3, 0x05D1, 0x05E8, 0x05D9,
        0x05DD, 0x05E2, 0x05D1, 0x05E8, 0x05D9, 0x05EA
    };
    static const uint32_t japanese[] = {
        0x305D, 0x306E, 0x30B9, 0x30D4, 0x30FC, 0x30C9, 0x3067
    };

    expect_encode(arabic, sizeof(arabic) / sizeof(arabic[0]),
                  "egbpdaj6bu4bxfgehfvwxn");
    expect_encode(chinese, sizeof(chinese) / sizeof(chinese[0]),
                  "ihqwcrb4cv8a8dqg056pqjye");
    expect_encode(hebrew, sizeof(hebrew) / sizeof(hebrew[0]),
                  "4dbcagdahymbxekheh6e0a7fei0b");
    expect_encode(japanese, sizeof(japanese) / sizeof(japanese[0]),
                  "d9juau41awczczp");
    expect_decode("egbpdaj6bu4bxfgehfvwxn", arabic,
                  sizeof(arabic) / sizeof(arabic[0]));
    expect_decode("ihqwcrb4cv8a8dqg056pqjye", chinese,
                  sizeof(chinese) / sizeof(chinese[0]));
    expect_decode("4dbcagdahymbxekheh6e0a7fei0b", hebrew,
                  sizeof(hebrew) / sizeof(hebrew[0]));
    expect_decode("d9juau41awczczp", japanese,
                  sizeof(japanese) / sizeof(japanese[0]));
}

static void test_ascii_and_limits(void)
{
    static const uint32_t abc[] = {0x0061, 0x0062, 0x0063};
    static const uint32_t bucher[] = {0x0062, 0x00FC, 0x0063, 0x0068, 0x0065,
                                      0x0072};
    char ascii_out[8];
    char bad[8];
    uint32_t cps_out[8];
    size_t out_len = 99;

    expect_encode(abc, 3, "abc-");
    expect_decode("abc-", abc, 3);
    assert(xi__punycode_encode(NULL, 0, ascii_out, sizeof(ascii_out),
                               &out_len) == XI_PUNY_OK);
    assert(out_len == 0);
    assert(xi__punycode_decode("", 0, cps_out, 8, &out_len) == XI_PUNY_OK);
    assert(out_len == 0);

    assert(xi__punycode_encode(bucher, 6, ascii_out, 4, &out_len) ==
           XI_PUNY_NOSPACE);
    assert(xi__punycode_decode("bcher-kva", 9, cps_out, 3, &out_len) ==
           XI_PUNY_NOSPACE);

    assert(xi__punycode_decode("!", 1, cps_out, 8, &out_len) ==
           XI_PUNY_INVALID);
    assert(xi__punycode_decode("a-9", 3, cps_out, 8, &out_len) ==
           XI_PUNY_INVALID);
    assert(xi__punycode_decode("a-!", 3, cps_out, 8, &out_len) ==
           XI_PUNY_INVALID);
    assert(xi__punycode_decode("999999999999999999999999", 24, cps_out, 8,
                               &out_len) != XI_PUNY_OK);
    memcpy(bad, "a", 2);
    assert(xi__punycode_decode(bad, 1, cps_out, 8, &out_len) == XI_PUNY_OK);
}

static void test_roundtrip(void)
{
    static const uint32_t mixed[] = {0x0061, 0x00E9, 0x4E2D, 0x0301, 0x007A};
    char enc[64];
    uint32_t dec[64];
    size_t enc_len = 0;
    size_t dec_len = 0;

    assert(xi__punycode_encode(mixed, sizeof(mixed) / sizeof(mixed[0]), enc,
                               sizeof(enc), &enc_len) == XI_PUNY_OK);
    assert(xi__punycode_decode(enc, enc_len, dec, 64, &dec_len) ==
           XI_PUNY_OK);
    assert(dec_len == sizeof(mixed) / sizeof(mixed[0]));
    assert(memcmp(dec, mixed, sizeof(mixed)) == 0);
}

int main(void)
{
    test_bucher();
    test_rfc3492();
    test_ascii_and_limits();
    test_roundtrip();
    puts("xi_punycode ok");
    return 0;
}
