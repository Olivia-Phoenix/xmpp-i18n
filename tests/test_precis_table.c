#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "xi_precis_table.h"

int main(void)
{
    uint32_t out[3];

    assert(strcmp(XI_PRECIS_UNICODE_VERSION, "18.0.0") == 0);
    assert(xi_precis_class(0x0041) == XI_PRECIS_PVALID);
    assert(xi_precis_class(0x00DF) == XI_PRECIS_PVALID);
    assert(xi_precis_class(0x0030) == XI_PRECIS_PVALID);
    assert(xi_precis_class(0x002D) == XI_PRECIS_PVALID);
    assert(xi_precis_class(0x0040) == XI_PRECIS_PVALID);
    assert(xi_precis_class(0x2163) == XI_PRECIS_DISALLOWED);
    assert(xi_precis_class(0x200D) == XI_PRECIS_CONTEXTJ);
    assert(xi_precis_class(0x200C) == XI_PRECIS_CONTEXTJ);
    assert(xi_precis_class(0x00B7) == XI_PRECIS_CONTEXTO);
    assert(xi_precis_class(0x0009) == XI_PRECIS_DISALLOWED);
    assert(xi_precis_class(0x00AD) == XI_PRECIS_DISALLOWED);

    assert(xi_precis_freeform(0x221E) == 1);
    assert(xi_precis_freeform(0x1680) == 1);
    assert(xi_precis_freeform(0x0020) == 1);
    assert(xi_precis_freeform(0x0009) == 0);
    assert(xi_precis_freeform(0xE000) == 0);
    assert(xi_precis_freeform(0x2163) == 1);

    assert(xi_precis_script_of(0x03B1) == XI_SCRIPT_GREEK);
    assert(xi_precis_script_of(0x05D0) == XI_SCRIPT_HEBREW);
    assert(xi_precis_script_of(0x3042) == XI_SCRIPT_HIRAGANA);
    assert(xi_precis_script_of(0x30A2) == XI_SCRIPT_KATAKANA);
    assert(xi_precis_script_of(0x4E00) == XI_SCRIPT_HAN);
    assert(xi_precis_script_of(0x0041) == XI_SCRIPT_OTHER);

    assert(xi_precis_joining_of(0x0627) == XI_JOIN_R);
    assert(xi_precis_joining_of(0x0644) == XI_JOIN_D);
    assert(xi_precis_joining_of(0x0041) == XI_JOIN_OTHER);
    assert(xi_precis_joining_of(0x0670) == XI_JOIN_T);
    assert(xi_precis_joining_of(0x06ED) == XI_JOIN_T);
    assert(xi_precis_joining_of(0x200C) == XI_JOIN_OTHER);
    assert(xi_precis_joining_of(0x0600) == XI_JOIN_OTHER);

    assert(xi_precis_lower_override(0x0130, out) == 2);
    assert(out[0] == 0x0069 && out[1] == 0x0307);
    assert(xi_precis_lower_override(0x00DF, out) == 0);

    puts("xi_precis_table ok");
    return 0;
}
