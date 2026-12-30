/* Simulate a terminal exception record without raising a process fault. */
#include <string.h>
#define TA_LOG_LIMIT 4096
#include "../../../src/game_log.h"

static LONG WINAPI prior(EXCEPTION_POINTERS *ep)
{
    (void)ep;
    return EXCEPTION_CONTINUE_SEARCH;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    SetUnhandledExceptionFilter(prior);
    ta_game_log_start();
    if (!strcmp(argv[1], "ignore"))
        return ta_log_handle == INVALID_HANDLE_VALUE ? 0 : 2;
    if (ta_log_handle == INVALID_HANDLE_VALUE) return 3;
    if (!strcmp(argv[1], "roll")) {
        for (int i=0; i<180; i++) fprintf(stderr, "oversize test message repeated %d\n", i);
        for (int i=0; i<60; i++) {
            LARGE_INTEGER size;
            if (GetFileSizeEx(ta_log_handle, &size) && size.QuadPart < TA_LOG_LIMIT) break;
            Sleep(50);
        }
    }
    puts("guest stdout test");
    fprintf(stderr, "guest stderr test\n");
    if (ta_prior_filter != prior) return 4;
    EXCEPTION_RECORD record = {0};
    record.ExceptionCode = EXCEPTION_ACCESS_VIOLATION;
    record.ExceptionAddress = (PVOID)(ta_image+0x1000);
    record.NumberParameters = 2;
    record.ExceptionInformation[0] = 0;
    record.ExceptionInformation[1] = 0xFE812040;
    EXCEPTION_POINTERS ex = { &record, NULL };
    for (int i=0;i<2;i++)
        if (ta_log_unhandled(&ex) != EXCEPTION_CONTINUE_SEARCH) return 5;
    return 0;
}
