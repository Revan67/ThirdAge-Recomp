#pragma once
#include <stdint.h>

/* Guest physical bounds are inclusive. Returned addresses are Xbox VAs. */
uint32_t ta_contiguous_alloc(uint32_t size, uint32_t low, uint32_t high, uint32_t align);
int ta_contiguous_free(uint32_t va);
uint32_t ta_allocation_size(uint32_t va);
uint32_t ta_claim_gpu(uint32_t bytes);
void ta_contiguous_reset(void);
