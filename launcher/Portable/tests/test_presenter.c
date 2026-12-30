/* Run the patched framebuffer thread with an in-memory Win32 test double.
 * No real windows, monitor mode changes, process exits or user input. */
#include <windows.h>
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int created, destroyed, exited, blitted, switched, target_mode;
static UINT test_message;
static WNDPROC handler;
static RECT screen, fake_client;
static HWND fake = (HWND)0x101;

static int monitor_info(MONITORINFO *mon)
{
    mon->rcMonitor = screen;
    mon->rcWork = (RECT){0,0,2560,1400};
    if(mon->cbSize==sizeof(MONITORINFOEXA))
        strcpy(((MONITORINFOEXA*)mon)->szDevice,"fixture");
    return 1;
}
static HWND make_window(const char *title, DWORD style, int w, int h)
{
    assert(!strcmp(title,"Lord of the Rings: The Third Age"));
    assert((style & (target_mode ? WS_POPUP : WS_OVERLAPPEDWINDOW)) != 0);
    if(!target_mode) assert(w>=1920 && w<2100 && h>=1080 && h<1250);
    ++created;
    return fake;
}
static int show_window(void)
{
    handler(fake,WM_ACTIVATEAPP,TRUE,0);
    return 1;
}
static BOOL query(DEVMODEA *out)
{
    out->dmPelsWidth = 2560;
    out->dmPelsHeight = 1440;
    return TRUE;
}
static LONG change(DEVMODEA *mode, DWORD flags)
{
    assert(target_mode==2 && mode);
    if (flags==CDS_TEST) return DISP_CHANGE_SUCCESSFUL;
    if (flags==CDS_FULLSCREEN) {
        assert(!switched && mode->dmPelsWidth==1920 && mode->dmPelsHeight==1080);
        switched=1;
    } else {
        assert(!flags && switched && mode->dmPelsWidth==2560 && mode->dmPelsHeight==1440);
        switched=0;
    }
    screen = (RECT){0,0,(LONG)mode->dmPelsWidth,(LONG)mode->dmPelsHeight};
    return DISP_CHANGE_SUCCESSFUL;
}
static BOOL take_message(void)
{
    if (blitted) handler(fake,test_message,0,0);
    return FALSE;
}
static int draw(int x,int y,int w,int h,int sw,int sh)
{
    assert(sw==640 && sh==480 && y==0);
    assert((target_mode==2)==switched);
    if (target_mode==1) assert(x==320 && w==1920 && h==1440);
    else assert(x==240 && w==1440 && h==1080);
    assert(++blitted<=2);
    return h;
}
static void destroy(void)
{
    assert(created && !switched);
    ++destroyed;
    handler(fake,WM_DESTROY,0,0);
}
static void finish(int code)
{
    assert(code==0 && destroyed && test_message==WM_CLOSE);
    ++exited;
}

#define GetProcAddress(...) NULL
#define GetStockObject(...) NULL
#define LoadCursorA(...) NULL
#define RegisterClassA(wc) ((void)(handler=(wc)->lpfnWndProc))
#define GetMonitorInfoA(h,info) monitor_info(info)
#define MonitorFromPoint(...) ((HMONITOR)1)
#define GetForegroundWindow() fake
#define CreateWindowExA(ex,c,t,s,x,y,w,h,...) make_window(t,s,w,h)
#define ShowWindow(...) show_window()
#define SetWindowPos(...) ((void)0)
#define EnumDisplaySettingsExA(dev,index,out,flags) query(out)
#define ChangeDisplaySettingsExA(dev,mode,w,flags,data) change(mode,flags)
#define DefWindowProcA(...) 0
#define GetDC(...) ((HDC)1)
#define ReleaseDC(...) ((void)0)
#define PeekMessageA(...) take_message()
#define TranslateMessage(...) ((void)0)
#define DispatchMessageA(...) ((void)0)
#define IsIconic(...) 0
#define GetClientRect(hwnd,out) ((*(out)=fake_client),1)
#define SetStretchBltMode(...) ((void)0)
#define PatBlt(...) ((void)0)
#define StretchDIBits(dc,x,y,w,h,sx,sy,sw,sh,...) draw(x,y,w,h,sw,sh)
#define DestroyWindow(...) destroy()
#define ExitProcess(code) finish(code)
#include "fb_present.c"

ptrdiff_t xbox_GetMemoryOffset(void){return 0;}

int main(void)
{
    const char *modes[]={"windowed","borderless","fullscreen"};
    for (target_mode=0;target_mode<3;++target_mode) {
        for (int close=0;close<2;++close) {
            _putenv_s("THIRDAGE_DISPLAY_MODE",modes[target_mode]);
            screen=(RECT){0,0,2560,1440};
            fake_client=target_mode==1 ? screen : (RECT){0,0,1920,1080};
            created=destroyed=exited=blitted=switched=0;
            s_fb_running=s_fb_latched=1;
            s_fb_closed_by_user=0;
            test_message=close ? WM_CLOSE : WM_DESTROY;
            assert(fb_thread(NULL)==0);
            assert(!s_fb_running && created==1 && destroyed==1 && !switched);
            assert(blitted && exited==close && s_fb_closed_by_user==close);
        }
    }
    puts("PASS all three patched presentation paths, title, aspect, WM_CLOSE and internal teardown");
}
