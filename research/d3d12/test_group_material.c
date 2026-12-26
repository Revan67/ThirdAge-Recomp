// Standalone checks for the pending material group. No guest data required.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>

static struct {
    uint8_t copies[24][16];
    unsigned materials, flips;
} forest;
static jmp_buf failed;
static const char *reason;
static void forest_fail(const char *message) {
    reason = message;
    longjmp(failed, 1);
}
#include "group_material.h"

int main(void) {
    static uint8_t source[16] = {1, 2, 3, 4};
    uint8_t other[16];
    const unsigned slot = 23;
    forest.materials = 24;
    memcpy(forest.copies[slot], source, sizeof(source));
    materialSource[slot] = source;
    materialSize[slot] = sizeof(source);
    memcpy(other, source, sizeof(other));

    // Equal bytes at a different address take the original comparison.
    assert(!material_differs(slot, other, sizeof(other)));
    other[15] = 8;
    assert(material_differs(slot, other, sizeof(other)));
    assert(!material_differs(slot, source, 8));
    assert(!materialReuse);
    assert(!material_differs(slot, source, sizeof(source)));
    assert(materialReuse == (1u << slot));
    check_sources();

    // Mutation during a pending reuse must fail the pre-upload check.
    source[15] = 17;
    if (!setjmp(failed)) {
        check_sources();
        assert(0);
    }
    assert(!strcmp(reason, "material changed before upload"));
#ifdef TA_COMBAT_VALIDATE
    if (!setjmp(failed)) {
        material_differs(slot, source, sizeof(source));
        assert(0);
    }
    assert(!strcmp(reason, "material changed during collection"));
#endif

    // A new group gets its own copy and no previous reuse claims.
    materialReuse = 0;
    check_sources();
    memcpy(forest.copies[slot], source, sizeof(source));
    assert(!material_differs(slot, source, sizeof(source)));
    check_sources();
    puts("Material reuse passed");
    return 0;
}
