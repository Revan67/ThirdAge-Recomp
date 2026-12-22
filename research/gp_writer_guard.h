/* Research-only writer accounting and install reservation (Windows x64). */
#pragma once
#include <intrin.h>
#include <stdbool.h>
#include <stdint.h>

#define TA_GP_RESERVED UINT64_C(0x80000000)

static inline uint64_t ta_gp_writer_read(volatile long long *state)
{
    return (uint64_t)_InterlockedCompareExchange64(state, 0, 0);
}

static inline bool ta_gp_writer_try_enter(volatile long long *state)
{
    uint64_t current = ta_gp_writer_read(state);
    if (current & TA_GP_RESERVED) return false;
    return (uint64_t)_InterlockedCompareExchange64(
        state, (long long)(current + UINT64_C(0x100000001)), (long long)current) == current;
}

static inline void ta_gp_writer_leave(volatile long long *state)
{
    _InterlockedExchangeAdd64(state, 0xffffffffLL);
}

static inline bool ta_gp_try_reserve(volatile long long *state, uint64_t expected)
{
    if ((uint32_t)expected) return false;
    return (uint64_t)_InterlockedCompareExchange64(
        state, (long long)(expected | TA_GP_RESERVED), (long long)expected) == expected;
}

static inline void ta_gp_release(volatile long long *state)
{
    _InterlockedExchangeAdd64(state, -(long long)TA_GP_RESERVED);
}
