#include "xi_internal.h"

#include <string.h>

#define PUNY_BASE 36u
#define PUNY_TMIN 1u
#define PUNY_TMAX 26u
#define PUNY_SKEW 38u
#define PUNY_DAMP 700u
#define PUNY_INITIAL_BIAS 72u
#define PUNY_INITIAL_N 0x80u
#define PUNY_DELIMITER '-'
#define PUNY_MAX_U32 0xFFFFFFFFULL
#define PUNY_MAX_CP 0x10FFFFULL

static int basic_cp(uint64_t cp)
{
    return cp < 0x80u;
}

static int puny_digit_value(unsigned char c)
{
    if (c >= 'A' && c <= 'Z') return (int)(c - 'A');
    if (c >= 'a' && c <= 'z') return (int)(c - 'a');
    if (c >= '0' && c <= '9') return (int)(c - '0' + 26);
    return -1;
}

static char puny_digit_char(uint32_t d)
{
    if (d < 26u) return (char)('a' + d);
    return (char)('0' + (d - 26u));
}

static uint64_t puny_adapt(uint64_t delta, uint64_t numpoints, int first)
{
    uint64_t k = 0;

    delta = first ? delta / PUNY_DAMP : delta / 2u;
    delta += delta / numpoints;
    while (delta > ((PUNY_BASE - PUNY_TMIN) * PUNY_TMAX) / 2u) {
        delta /= PUNY_BASE - PUNY_TMIN;
        k += PUNY_BASE;
    }
    return k + (((PUNY_BASE - PUNY_TMIN + 1u) * delta) /
                (delta + PUNY_SKEW));
}

static uint64_t puny_threshold(uint64_t k, uint64_t bias)
{
    if (k <= bias) return PUNY_TMIN;
    if (k >= bias + PUNY_TMAX) return PUNY_TMAX;
    return k - bias;
}

static int valid_cp(uint64_t cp)
{
    return cp <= PUNY_MAX_CP && !(cp >= 0xD800u && cp <= 0xDFFFu);
}

int xi__punycode_encode(const uint32_t *in, size_t in_len,
                        char *out, size_t out_cap, size_t *out_len)
{
    uint64_t n = PUNY_INITIAL_N;
    uint64_t delta = 0;
    uint64_t bias = PUNY_INITIAL_BIAS;
    uint64_t h;
    uint64_t b = 0;
    size_t out_count = 0;
    size_t i;

    if (out_len == NULL || out == NULL || (in == NULL && in_len != 0)) {
        return XI_PUNY_INVALID;
    }
    for (i = 0; i < in_len; i++) {
        if (!valid_cp(in[i])) {
            return XI_PUNY_INVALID;
        }
        if (basic_cp(in[i])) {
            b++;
        }
    }
    if (in_len == 0) {
        *out_len = 0;
        return XI_PUNY_OK;
    }
    for (i = 0; i < in_len; i++) {
        if (basic_cp(in[i])) {
            if (out_count >= out_cap) return XI_PUNY_NOSPACE;
            out[out_count++] = (char)in[i];
        }
    }
    if (b > 0) {
        if (out_count >= out_cap) return XI_PUNY_NOSPACE;
        out[out_count++] = PUNY_DELIMITER;
    }
    h = b;

    while (h < in_len) {
        uint64_t m = PUNY_MAX_CP + 1u;

        for (i = 0; i < in_len; i++) {
            if (in[i] >= n && in[i] < m) {
                m = in[i];
            }
        }
        if (m > PUNY_MAX_CP) {
            return XI_PUNY_INVALID;
        }
        if (m - n > (PUNY_MAX_U32 - delta) / (h + 1u)) {
            return XI_PUNY_OVERFLOW;
        }
        delta += (m - n) * (h + 1u);
        n = m;

        for (i = 0; i < in_len; i++) {
            if (in[i] < n) {
                delta++;
                if (delta > PUNY_MAX_U32) return XI_PUNY_OVERFLOW;
            }
            if (in[i] == n) {
                uint64_t q = delta;
                uint64_t k = PUNY_BASE;

                for (;;) {
                    uint64_t t = puny_threshold(k, bias);

                    if (q < t) break;
                    if (out_count >= out_cap) return XI_PUNY_NOSPACE;
                    out[out_count++] =
                        puny_digit_char((uint32_t)(t + (q - t) %
                                                   (PUNY_BASE - t)));
                    q = (q - t) / (PUNY_BASE - t);
                    k += PUNY_BASE;
                }
                if (out_count >= out_cap) return XI_PUNY_NOSPACE;
                out[out_count++] = puny_digit_char((uint32_t)q);
                bias = puny_adapt(delta, h + 1u, h == b);
                delta = 0;
                h++;
            }
        }
        delta++;
        if (delta > PUNY_MAX_U32) return XI_PUNY_OVERFLOW;
        n++;
        if (n > PUNY_MAX_CP) return XI_PUNY_INVALID;
    }
    *out_len = out_count;
    return XI_PUNY_OK;
}

int xi__punycode_decode(const char *in, size_t in_len,
                        uint32_t *out, size_t out_cap, size_t *out_len)
{
    uint64_t n = PUNY_INITIAL_N;
    uint64_t i = 0;
    uint64_t bias = PUNY_INITIAL_BIAS;
    size_t out_count = 0;
    size_t in_pos;
    size_t last_delim = 0;
    int have_delim = 0;
    size_t k;

    if (out_len == NULL || (in == NULL && in_len != 0) ||
        (out == NULL && out_cap != 0)) {
        return XI_PUNY_INVALID;
    }
    if (in_len == 0) {
        *out_len = 0;
        return XI_PUNY_OK;
    }
    for (k = 0; k < in_len; k++) {
        unsigned char c = (unsigned char)in[k];

        if (c >= 0x80u) return XI_PUNY_INVALID;
        if (c == PUNY_DELIMITER) {
            last_delim = k;
            have_delim = 1;
        }
    }
    if (have_delim && last_delim > 0) {
        for (k = 0; k < last_delim; k++) {
            if (out_count >= out_cap) return XI_PUNY_NOSPACE;
            out[out_count++] = (unsigned char)in[k];
        }
        in_pos = last_delim + 1;
    } else {
        in_pos = 0;
    }

    while (in_pos < in_len) {
        uint64_t oldi = i;
        uint64_t w = 1;
        uint64_t kk = PUNY_BASE;
        uint64_t digit;
        uint64_t t;

        for (;;) {
            if (in_pos >= in_len) return XI_PUNY_INVALID;
            {
                int d = puny_digit_value((unsigned char)in[in_pos]);

                if (d < 0) return XI_PUNY_INVALID;
                digit = (uint64_t)d;
            }
            in_pos++;
            if (digit > (PUNY_MAX_U32 - i) / w) return XI_PUNY_OVERFLOW;
            i += digit * w;
            t = puny_threshold(kk, bias);
            if (digit < t) break;
            if (w > PUNY_MAX_U32 / (PUNY_BASE - t)) return XI_PUNY_OVERFLOW;
            w *= PUNY_BASE - t;
            kk += PUNY_BASE;
        }
        bias = puny_adapt(i - oldi, out_count + 1u, oldi == 0);
        if (i / (out_count + 1u) > PUNY_MAX_CP - n) return XI_PUNY_OVERFLOW;
        n += i / (out_count + 1u);
        i %= out_count + 1u;
        if (!valid_cp(n)) return XI_PUNY_INVALID;
        if (out_count >= out_cap) return XI_PUNY_NOSPACE;
        memmove(out + i + 1, out + i, (out_count - (size_t)i) * sizeof(*out));
        out[i] = (uint32_t)n;
        out_count++;
        i++;
    }
    *out_len = out_count;
    return XI_PUNY_OK;
}
