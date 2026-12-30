/* Stub every display I/O call. This test must not alter the desktop. */
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int support, already1080, queries, tests, switches, resets;
static BOOL WINAPI simulate_query(LPCSTR device, DWORD index, DEVMODEA *dest, DWORD flags)
{
    assert(!strcmp(device,"test") && index == ENUM_CURRENT_SETTINGS && !flags);
    ++queries;
    dest->dmPelsWidth = already1080 ? 1920 : 2560;
    dest->dmPelsHeight = already1080 ? 1080 : 1440;
    dest->dmDisplayFrequency = 120;
    return support >= 0;
}
static LONG WINAPI simulate_change(LPCSTR device, DEVMODEA *mode, HWND window, DWORD flags, LPVOID data)
{
    assert(mode && !strcmp(device,"test") && !window && !data);
    if (flags==0) {
        assert(mode->dmPelsWidth==2560 && mode->dmPelsHeight==1440 && mode->dmDisplayFrequency==120);
        ++resets;
        return DISP_CHANGE_SUCCESSFUL;
    }
    assert(mode->dmPelsWidth==1920 && mode->dmPelsHeight==1080);
    assert(mode->dmFields==(DM_PELSWIDTH|DM_PELSHEIGHT));
    if (flags == CDS_TEST) {
        ++tests;
        return support ? DISP_CHANGE_SUCCESSFUL : DISP_CHANGE_BADMODE;
    }
    assert(flags==CDS_FULLSCREEN && tests>switches);
    ++switches;
    return support==1 ? DISP_CHANGE_SUCCESSFUL : DISP_CHANGE_FAILED;
}
#define EnumDisplaySettingsExA simulate_query
#define ChangeDisplaySettingsExA simulate_change
#define TA_MODE_TEST
#include "../../../src/display.h"

int main(void)
{
    strcpy(ta_screen.device,"test");
    ta_screen.mode=ta_mode("windowed");
    ta_enter();
    ta_screen.mode=ta_mode("borderless");
    ta_enter();
    ta_restore();
    assert(!queries && !switches && !resets);
    for (support=-1;support<=2;++support) {
        ta_screen.mode=ta_mode("fullscreen");
        ta_enter(); ta_enter();
        if (support==1) {
            assert(ta_screen.switched && ta_screen.mode==TA_FULLSCREEN && switches==1);
            ta_restore(); ta_restore();
            assert(resets==1 && !ta_screen.switched);
            ta_enter(); ta_restore(); /* focus returns, then user exits */
            assert(resets==2 && switches==2);
        } else {
            assert(ta_screen.mode==TA_BORDERLESS && !ta_screen.switched);
            ta_restore();
        }
        assert(!ta_screen.changing);
    }
    assert(tests==4 && switches==3 && resets==2);
    ta_screen.mode=ta_mode("fullscreen");
    RECT desktop = {0,0,TA_OUTPUT_W,TA_OUTPUT_H};
    RECT frame = ta_fit(desktop,640,480,1);
    assert(frame.left==240 && frame.right==1680 && frame.bottom==1080);
    already1080=support=1;
    ta_enter(); ta_restore();
    assert(switches==3 && resets==2);
    puts("PASS temporary 1080p mode, restore, focus, unsupported mode, failed switch, desktop unchanged");
}
