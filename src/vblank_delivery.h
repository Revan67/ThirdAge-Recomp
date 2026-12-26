#pragma once
#include <stdint.h>

int thirdage_vblank_begin(uint32_t event_va, uint32_t callback_va);
void thirdage_vblank_end(void);
void thirdage_vblank_wait_return(uint32_t event_va, uint32_t status);
