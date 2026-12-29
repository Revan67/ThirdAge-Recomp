/* Host-only exercise of the actual gameplay allocator, including on Release. */
#include "kernel.h"
#include "xbox_memory_layout.h"
#include "ta_contiguous.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
#define BASE XBOX_CONTIG_BASE
#define CAP (XBOX_CONTIG_SIZE - XBOX_GPU_INSTANCE_DEFAULT)
static unsigned char *memory;
void *xbox_GetContiguousMemoryBase(size_t *len)
{
    if (len) *len = XBOX_CONTIG_SIZE;
    return memory;
}
uint32_t xbox_HeapBlockSize(uint32_t va) { return va == 0x233000u ? 123u : 0; }

static DWORD WINAPI worker(void *arg)
{
    unsigned char value = (unsigned char)(uintptr_t)arg;
    for (unsigned i = 0; i < 2000; ++i) {
        uint32_t size = 4096 + i;
        uint32_t a = xbox_ContiguousAlloc(size, 4096);
        CHECK(a && ta_allocation_size(a) == size);
        unsigned char *p = memory + (a - BASE);
        CHECK(!p[0] && !p[size - 1]);
        p[0] = p[size - 1] = value;
        if (i % 16 == 0) SwitchToThread();
        CHECK(p[0] == value && p[size - 1] == value);
        CHECK(ta_contiguous_free(a));
    }
    return 0;
}

static void check_boundaries(void)
{
    ta_contiguous_reset();
    CHECK(!ta_contiguous_alloc(50, 1, 49, 1));
    CHECK(!xbox_ContiguousAlloc(UINT32_MAX, 0));
    CHECK(!xbox_ContiguousAlloc(0, 4096));
    CHECK(!xbox_ContiguousAlloc(4096, 12288));
    CHECK(!ta_contiguous_alloc(32, UINT32_MAX - 6, UINT32_MAX, 8192));
    CHECK(!ta_contiguous_alloc(32, 200, 1, 4096));
    CHECK(ta_allocation_size(0x233000) == 123);
    CHECK(!ta_contiguous_free(0x233000));
    CHECK(!ta_contiguous_free(0));
    CHECK(ta_claim_gpu(UINT32_MAX) == BASE + CAP);
    CHECK(!ta_claim_gpu(XBOX_CONTIG_SIZE + 1));
    CHECK(ta_contiguous_alloc(5000, 8192, 13191, 1) == BASE + 8192);
    CHECK(!ta_contiguous_alloc(5000, 8192, 13191, 1));
    CHECK(ta_allocation_size(BASE + 12288) == 904);
    CHECK(!ta_allocation_size(BASE + 13192));
    CHECK(!ta_contiguous_free(BASE + 12288));
    CHECK(!ta_contiguous_free(BASE + 8193));
    CHECK(!ta_contiguous_free(0xF0002000));
    CHECK(ta_contiguous_free(BASE + 8192));
    CHECK(!ta_contiguous_free(BASE + 8192));
    CHECK(!ta_allocation_size(BASE + 8192));
    CHECK(xbox_ContiguousAllocatedBytes() == 13192);
    CHECK(!ta_contiguous_alloc(1, CAP, UINT32_MAX, 1));
    ta_contiguous_reset();
    CHECK(ta_claim_gpu(1024 * 1024) == BASE + XBOX_CONTIG_SIZE - 1024 * 1024);
    CHECK(!ta_contiguous_alloc(1, CAP - 4096, UINT32_MAX, 4096));
    ta_contiguous_reset();
    CHECK(xbox_ContiguousAlloc(8192, 1) == BASE);
    CHECK(xbox_ContiguousAlloc(4096, 4096) == BASE + 8192);
    CHECK(xbox_ContiguousAlloc(CAP - 12288, 4096) == BASE + 12288);
    CHECK(!xbox_ContiguousAlloc(1, 4096));
    CHECK(!ta_claim_gpu(XBOX_GPU_INSTANCE_DEFAULT + 1));
    CHECK(ta_contiguous_free(BASE + 8192) && ta_contiguous_free(BASE));
    CHECK(xbox_ContiguousAlloc(12288, 16384) == BASE);
    CHECK(memory[CAP] == 0x5a && memory[XBOX_CONTIG_SIZE - 1] == 0x5a);
    ta_contiguous_reset();
    CHECK(!xbox_ContiguousAllocatedBytes());
    CHECK(_putenv_s("RECOMP_APU_DSP_ACK", "0x80500810,0x80600810") == 0);
    for (uint32_t addr = 0x4d0000; addr <= 0x600000; addr += addr == 0x4d0000 ? 0x30000 : 0x100000) {
        uint32_t a = ta_contiguous_alloc(49152, addr, addr + 49151, 16384);
        CHECK(a == BASE + addr);
        CHECK(ta_contiguous_free(a) && !ta_allocation_size(a));
        CHECK(!ta_contiguous_alloc(1, addr, addr + 4095, 4096));
    }
    CHECK(_putenv_s("RECOMP_APU_DSP_ACK", "") == 0);
}

int main(void)
{
    CHECK(!xbox_ContiguousAlloc(4, 4096));
    memory = malloc(XBOX_CONTIG_SIZE);
    CHECK(memory);
    memset(memory, 0x5a, XBOX_CONTIG_SIZE);
    check_boundaries();
    ta_contiguous_reset();
    for (unsigned i = 0; i < 60000; ++i) {
        uint32_t a = xbox_ContiguousAlloc(18620, 1);
        CHECK(a == BASE && ta_allocation_size(a) == 18620);
        CHECK(!memory[0] && !memory[18619] && !memory[20479]);
        memory[0] = memory[18619] = memory[20479] = 1;
        CHECK(ta_contiguous_free(a) && memory[0] && !ta_allocation_size(a));
    }
    CHECK(xbox_ContiguousAllocatedBytes() == 18620);
    HANDLE threads[4];
    for (unsigned i = 0; i < 4; ++i) {
        threads[i] = CreateThread(NULL, 0, worker, (void *)(uintptr_t)(i + 1), 0, NULL);
        CHECK(threads[i]);
    }
    CHECK(WaitForMultipleObjects(4, threads, TRUE, 15000) == WAIT_OBJECT_0);
    for (unsigned i = 0; i < 4; ++i) CloseHandle(threads[i]);
    puts("Passed range, alignment, query, coalescing, GPU and audio guards, 60000 reuse pairs, 8000 concurrent pairs");
    free(memory);
    return 0;
}
