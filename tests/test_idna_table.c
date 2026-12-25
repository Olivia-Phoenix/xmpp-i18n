#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "xi_idna_table.h"

int main(void)
{
    const xi_idna_map_entry *e;

    assert(strcmp(XI_IDNA_UNICODE_VERSION, "18.0.0") == 0);
    assert(xi_idna_status(0x0061) == XI_IDNA_VALID);
    assert(xi_idna_status(0x0041) == XI_IDNA_MAPPED);
    e = xi_idna_mapping(0x0041);
    assert(e != NULL && e->len == 1 && xi_idna_map_cp(e, 0) == 0x0061);
    e = xi_idna_mapping(0xFDFA);
    assert(e != NULL && e->len == 18 && xi_idna_map_cp(e, 0) == 0x0635 &&
           xi_idna_map_cp(e, 17) == 0x0645);
    assert(xi_idna_status(0x00DF) == XI_IDNA_DEVIATION);
    assert(xi_idna_status(0x03C2) == XI_IDNA_DEVIATION);
    e = xi_idna_mapping(0x1E9E);
    assert(e != NULL && e->len == 1 && xi_idna_map_cp(e, 0) == 0x00DF);
    e = xi_idna_mapping(0x3002);
    assert(e != NULL && e->len == 1 && xi_idna_map_cp(e, 0) == 0x002E);
    assert(xi_idna_status(0x00AD) == XI_IDNA_IGNORED);
    assert(xi_idna_status(0x0378) == XI_IDNA_DISALLOWED);
    assert(xi_idna_mapping(0x0061) == NULL);

    puts("xi_idna_table ok");
    return 0;
}
