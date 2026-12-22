#include "gp_writer_guard.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d\n", __LINE__); return 1; } } while (0)

int main(void)
{
    volatile long long state = 0;
    uint64_t before = ta_gp_writer_read(&state);
    CHECK(ta_gp_writer_try_enter(&state));
    CHECK(!ta_gp_try_reserve(&state, before));
    CHECK(ta_gp_writer_try_enter(&state));
    CHECK((uint32_t)ta_gp_writer_read(&state) == 2);
    ta_gp_writer_leave(&state);
    ta_gp_writer_leave(&state);
    uint64_t now = ta_gp_writer_read(&state);
    CHECK(!(uint32_t)now && now != before);
    CHECK(!ta_gp_try_reserve(&state, before));
    CHECK(ta_gp_try_reserve(&state, now));
    CHECK(!ta_gp_writer_try_enter(&state));
    CHECK(!ta_gp_try_reserve(&state, now));
    ta_gp_release(&state);
    CHECK(ta_gp_writer_read(&state) == now);
    CHECK(ta_gp_writer_try_enter(&state));
    ta_gp_writer_leave(&state);
    CHECK(!ta_gp_try_reserve(&state, now));
    puts("GP writer reservation: overlap, stale epoch and release checks passed");
    return 0;
}
