/* Contiguous memory for the gameplay runtime. The backing mapping and
 * tiled alias remain owned by the pinned memory layout. No guest headers
 * are stored in memory that can be read or overwritten by the devices. */
#include "kernel.h"
#include "xbox_memory_layout.h"
#include "ta_contiguous.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PAGE_BYTES = 4096, PAGES = XBOX_CONTIG_SIZE / PAGE_BYTES };
static SRWLOCK arena_lock = SRWLOCK_INIT;
/* Zero means free. Each occupied page names its first page plus one. */
static uint16_t owner[PAGES];
static uint32_t length[PAGES];
static uint32_t limit = XBOX_CONTIG_SIZE - XBOX_GPU_INSTANCE_DEFAULT;
static volatile LONG extent;
static uint32_t cursor;

/* The APU legacy doorbell can keep writing after the guest frees its
 * bootstrap buffer. Match dsp_ack_init's list and retire that allocation
 * until teardown. Never hand its storage to a different owner. */
static int has_doorbell(uint32_t va, uint32_t bytes)
{
    /* The guarded GP code also recognizes this original slot directly. */
    if (va <= 0x804D0810u && va + bytes > 0x804D0810u) return 1;
    const char *spec = getenv("RECOMP_APU_DSP_ACK");
    if (!spec || !*spec) return 0;
    char buf[256], *end;
    strncpy(buf, spec, sizeof buf - 1);
    buf[sizeof buf - 1] = 0;
    int count = 0;
    for (char *p = buf; *p && count < 8; p = (*end == ',') ? end + 1 : end) {
        uint32_t addr = strtoul(p, &end, 0);
        if (end == p) break;
        if (addr) {
            ++count;
            if ((uint64_t)addr + 4 > va && addr < va + bytes) return 1;
        }
    }
    return 0;
}

void ta_contiguous_reset(void)
{
    AcquireSRWLockExclusive(&arena_lock);
    cursor = 0;
    memset(owner, 0, sizeof owner);
    memset(length, 0, sizeof length);
    limit = XBOX_CONTIG_SIZE - XBOX_GPU_INSTANCE_DEFAULT;
    InterlockedExchange(&extent, 0);
    ReleaseSRWLockExclusive(&arena_lock);
}

/* The renderer uses this to distinguish physical offsets from guest
 * virtual addresses, including across holes. It is not a live byte count. */
uint32_t xbox_ContiguousAllocatedBytes(void)
{
    return (uint32_t)ReadAcquire(&extent);
}

uint32_t ta_claim_gpu(uint32_t bytes)
{
    uint32_t result = 0;
    if (bytes == UINT32_MAX) bytes = XBOX_GPU_INSTANCE_DEFAULT;
    if (bytes > XBOX_CONTIG_SIZE) return 0;
    AcquireSRWLockExclusive(&arena_lock);
    uint32_t start = XBOX_CONTIG_SIZE - bytes;
    uint32_t floor = start & ~(PAGE_BYTES - 1u);
    if (floor >= (uint32_t)extent) {
        if (floor < limit) limit = floor;
        result = XBOX_CONTIG_BASE + start;
    }
    ReleaseSRWLockExclusive(&arena_lock);
    return result;
}

uint32_t ta_contiguous_alloc(uint32_t size, uint32_t low, uint32_t high, uint32_t align)
{
    if (!size || size > XBOX_CONTIG_SIZE || low > high) return 0;
    if (align < PAGE_BYTES) align = PAGE_BYTES;
    if (align & (align - 1)) return 0;
    const uint32_t pages = (size + PAGE_BYTES - 1) / PAGE_BYTES;
    const uint64_t mask = (uint64_t)align - 1;
    uint32_t result = 0;
    AcquireSRWLockExclusive(&arena_lock);
    uint8_t *base = (uint8_t *)xbox_GetContiguousMemoryBase(NULL);
    /* Preserve boot placement (including the first DSP command block).
     * After a free, try that space first. Retry from low for alignment
     * holes and exact physical requests before reporting no fit. */
    uint32_t from = cursor > low ? cursor : low;
    uint64_t start = ((uint64_t)from + mask) & ~mask;
    while (base) {
        if (start + size > limit || start + size - 1 > high) {
            if (from == low) break;
            from = low;
            start = ((uint64_t)low + mask) & ~mask;
            continue;
        }
        uint32_t first = (uint32_t)start / PAGE_BYTES;
        uint32_t i = first;
        while (i < first + pages && !owner[i]) ++i;
        if (i < first + pages) {
            /* Skip the entire conflicting allocation, including its padding. */
            if (owner[i] == UINT16_MAX) {
                start = ((uint64_t)(i + 1) * PAGE_BYTES + mask) & ~mask;
                continue;
            }
            uint32_t head = owner[i] - 1;
            start = (head * PAGE_BYTES + length[head] + mask) & ~mask;
            continue;
        }
        for (i = first; i < first + pages; ++i) owner[i] = (uint16_t)(first + 1);
        if (from == cursor) cursor = (first + pages) * PAGE_BYTES;
        length[first] = size;
        memset(base + start, 0, (size_t)pages * PAGE_BYTES);
        uint32_t end = (uint32_t)start + size;
        if (end > (uint32_t)extent) InterlockedExchange(&extent, (LONG)end);
        result = XBOX_CONTIG_BASE + (uint32_t)start;
        break;
    }
    ReleaseSRWLockExclusive(&arena_lock);
    if (!result)
        fprintf(stderr, "  [CONTIG] no fit (%u bytes, range %08X..%08X, alignment %u)\n",
                size, low, high, align);
    return result;
}

uint32_t xbox_ContiguousAlloc(uint32_t size, uint32_t alignment)
{
    return ta_contiguous_alloc(size, 0, UINT32_MAX, alignment);
}

int ta_contiguous_free(uint32_t va)
{
    const uint32_t offset = va - XBOX_CONTIG_BASE;
    if (offset >= XBOX_CONTIG_SIZE || offset % PAGE_BYTES) return 0;
    const uint32_t first = offset / PAGE_BYTES;
    int found = 0;
    AcquireSRWLockExclusive(&arena_lock);
    if (owner[first] == first + 1) {
        uint32_t pages = (length[first] + PAGE_BYTES - 1) / PAGE_BYTES;
        /* Only an exact guest free releases pages. Do not touch backing
         * bytes on release, or infer lifetime from graphics/audio usage. */
        int pinned = has_doorbell(va, pages * PAGE_BYTES);
        memset(&owner[first], pinned ? 0xff : 0, pages * sizeof owner[0]);
        if (!pinned && offset < cursor) cursor = offset;
        length[first] = 0;
        found = 1;
    }
    ReleaseSRWLockExclusive(&arena_lock);
    return found;
}

uint32_t ta_allocation_size(uint32_t va)
{
    uint32_t offset = va - XBOX_CONTIG_BASE;
    if (offset >= XBOX_CONTIG_SIZE) return xbox_HeapBlockSize(va);
    AcquireSRWLockShared(&arena_lock);
    uint32_t tag = owner[offset / PAGE_BYTES];
    uint32_t size = 0;
    if (tag && tag != UINT16_MAX && offset - (tag - 1) * PAGE_BYTES < length[tag - 1])
        size = length[tag - 1] - (offset - (tag - 1) * PAGE_BYTES);
    ReleaseSRWLockShared(&arena_lock);
    return size;
}
