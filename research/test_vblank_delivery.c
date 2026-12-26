// Windows test. Compile with src/vblank_delivery.c and /I src.
// Simulate a host wake during delivery, before the guest clock store.
#include <windows.h>
#include <stdio.h>
#include "vblank_delivery.h"

enum { EVENT_VA = 0x23824C, CALLBACK_VA = 0xBF1E0, TRIALS = 4096 };
static HANDLE signal_event, observed, done, next_trial;
static volatile LONG published;
static volatile LONG errors;

static DWORD WINAPI consumer(void *unused)
{
    (void)unused;
    for (LONG i = 1; i <= TRIALS; ++i) {
        // One notification per trial even if a broken consumer returns
        // while the previous manual-reset signal is still asserted.
        if (WaitForSingleObject(next_trial, 5000) != WAIT_OBJECT_0)
            return 4;
        if (WaitForSingleObject(signal_event, 5000) != WAIT_OBJECT_0)
            return 1;
        // These must return even while the publisher owns the lock.
        thirdage_vblank_wait_return(EVENT_VA + 4, WAIT_OBJECT_0);
        thirdage_vblank_wait_return(EVENT_VA, WAIT_TIMEOUT);
        if (InterlockedCompareExchange(&published, 0, 0) != i - 1)
            InterlockedIncrement(&errors);
        if (!SetEvent(observed))
            return 2;
        thirdage_vblank_wait_return(EVENT_VA, WAIT_OBJECT_0);
        if (InterlockedCompareExchange(&published, 0, 0) != i)
            InterlockedIncrement(&errors);
        if (!SetEvent(done))
            return 3;
    }
    return 0;
}

int main(void)
{
    if (thirdage_vblank_begin(EVENT_VA + 4, CALLBACK_VA) ||
        thirdage_vblank_begin(EVENT_VA, 0) ||
        thirdage_vblank_begin(EVENT_VA, CALLBACK_VA + 4))
        return 1;
    signal_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    observed = CreateEventW(NULL, FALSE, FALSE, NULL);
    done = CreateEventW(NULL, FALSE, FALSE, NULL);
    next_trial = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!signal_event || !observed || !done || !next_trial)
        return 2;
    HANDLE thread = CreateThread(NULL, 0, consumer, NULL, 0, NULL);
    if (!thread)
        return 3;
    for (LONG i = 1; i <= TRIALS; ++i) {
        if (!thirdage_vblank_begin(EVENT_VA, CALLBACK_VA))
            return 4;
        if (!SetEvent(next_trial) || !SetEvent(signal_event) ||
            WaitForSingleObject(observed, 5000) != WAIT_OBJECT_0)
            return 5;
        if (!ResetEvent(signal_event))
            return 6;
        InterlockedExchange(&published, i);
        thirdage_vblank_end();
        if (WaitForSingleObject(done, 5000) != WAIT_OBJECT_0)
            return 7;
    }
    DWORD status;
    if (WaitForSingleObject(thread, 5000) != WAIT_OBJECT_0 ||
        !GetExitCodeThread(thread, &status) || status)
        return 8;
    CloseHandle(thread);
    CloseHandle(signal_event);
    CloseHandle(observed);
    CloseHandle(done);
    CloseHandle(next_trial);
    printf("%d early wakes, %ld ordering errors\n", TRIALS, errors);
    return errors != 0;
}
