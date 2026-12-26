#include "vblank_delivery.h"
#include <windows.h>

// The guest DPC signals the event and then calls the clock publisher.
// A separate Windows game thread can otherwise consume the old tick
// between those operations. This lock is distinct from the bridge's
// reset/signal lock, which SetEvent itself acquires.
static SRWLOCK delivery = SRWLOCK_INIT;
enum { VBLANK_EVENT = 0x0023824C, PUBLISH_CLOCK = 0x000BF1E0 };

int thirdage_vblank_begin(uint32_t event_va, uint32_t callback_va)
{
    if (event_va != VBLANK_EVENT || callback_va != PUBLISH_CLOCK)
        return 0;
    AcquireSRWLockExclusive(&delivery);
    return 1;
}

void thirdage_vblank_end(void)
{
    ReleaseSRWLockExclusive(&delivery);
}

void thirdage_vblank_wait_return(uint32_t event_va, uint32_t status)
{
    // Only after the original wait succeeds. Do not wait for a future
    // signal, synthesize a delta, or change the guest's event state.
    if (event_va != VBLANK_EVENT || status != 0)
        return;
    AcquireSRWLockShared(&delivery);
    ReleaseSRWLockShared(&delivery);
}
