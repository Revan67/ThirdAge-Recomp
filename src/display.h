/* Shared Win32 presentation. The guest surfaces stay 640x480. */
#pragma once
#include <windows.h>
#include <string.h>
#include <stdlib.h>

#define TA_GAME_TITLE "Lord of the Rings: The Third Age"
enum { TA_WINDOWED, TA_BORDERLESS, TA_FULLSCREEN };
enum { TA_OUTPUT_W = 1920, TA_OUTPUT_H = 1080 };

static int ta_mode(const char *value)
{
    if (value && !strcmp(value, "borderless")) return TA_BORDERLESS;
    if (value && !strcmp(value, "fullscreen")) return TA_FULLSCREEN;
    return TA_WINDOWED;
}

static RECT ta_fit(RECT area, int width, int height, int allow_upscale)
{
    int w = area.right - area.left, h = area.bottom - area.top;
    if (w <= 0 || h <= 0 || width <= 0 || height <= 0)
        return (RECT){area.left, area.top, area.left, area.top};
    if (!allow_upscale) {
        if (w > width) w = width;
        if (h > height) h = height;
    }
    if ((long long)w * height > (long long)h * width)
        w = MulDiv(h, width, height);
    else
        h = MulDiv(w, height, width);
    int x = area.left + (area.right - area.left - w) / 2;
    int y = area.top + (area.bottom - area.top - h) / 2;
    return (RECT){x, y, x + w, y + h};
}

#ifndef TA_GEOMETRY_ONLY
/* Accessed on the framebuffer thread only. The application never changes
 * registry settings. Restore the active monitor's exact mode on focus loss. */
typedef struct {
    int mode;
    BOOL switched, changing;
    char device[CCHDEVICENAME];
    DEVMODEA prior;
} TaScreen;

static TaScreen ta_screen;

static void ta_restore(void)
{
    if (!ta_screen.switched || ta_screen.changing) return;
    ta_screen.changing = TRUE;
    if (ChangeDisplaySettingsExA(ta_screen.device, &ta_screen.prior, NULL, 0, NULL)
            != DISP_CHANGE_SUCCESSFUL)
        ChangeDisplaySettingsExA(ta_screen.device, NULL, NULL, 0, NULL);
    ta_screen.switched = FALSE;
    ta_screen.changing = FALSE;
}

static void ta_enter(void)
{
    if (ta_screen.mode != TA_FULLSCREEN || ta_screen.switched || ta_screen.changing)
        return;
    DEVMODEA *old = &ta_screen.prior;
    memset(old, 0, sizeof(*old));
    old->dmSize = sizeof(*old);
    if (!EnumDisplaySettingsExA(ta_screen.device, ENUM_CURRENT_SETTINGS, old, 0)) {
        ta_screen.mode = TA_BORDERLESS;
        return;
    }
    if (old->dmPelsWidth == TA_OUTPUT_W && old->dmPelsHeight == TA_OUTPUT_H) return;

    DEVMODEA target = {0};
    target.dmSize = sizeof(target);
    target.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
    target.dmPelsWidth = TA_OUTPUT_W;
    target.dmPelsHeight = TA_OUTPUT_H;
    ta_screen.changing = TRUE;
    if (ChangeDisplaySettingsExA(ta_screen.device, &target, NULL, CDS_TEST, NULL) == DISP_CHANGE_SUCCESSFUL &&
        ChangeDisplaySettingsExA(ta_screen.device, &target, NULL, CDS_FULLSCREEN, NULL) == DISP_CHANGE_SUCCESSFUL) {
        ta_screen.switched = TRUE;
    } else {
        ta_screen.mode = TA_BORDERLESS;
    }
    ta_screen.changing = FALSE;
}

#ifndef TA_MODE_TEST
static void ta_cover_monitor(HWND hwnd)
{
    MONITORINFO info = {.cbSize = sizeof(info)};
    if (!GetMonitorInfoA(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &info)) return;
    RECT r = info.rcMonitor;
    SetWindowPos(hwnd, HWND_TOP, r.left, r.top, r.right-r.left, r.bottom-r.top, SWP_NOACTIVATE);
}

static LRESULT CALLBACK ta_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ACTIVATEAPP && !s_fb_closed_by_user && ta_screen.mode == TA_FULLSCREEN && !ta_screen.changing) {
        if (!wp) {
            ta_restore();
            if (IsWindowVisible(hwnd) && !IsIconic(hwnd)) ShowWindow(hwnd, SW_MINIMIZE);
        } else {
            ta_enter();
            ta_cover_monitor(hwnd);
        }
    } else if (msg == WM_DISPLAYCHANGE && ta_screen.mode != TA_WINDOWED &&
               !ta_screen.changing && !IsIconic(hwnd)) {
        ta_cover_monitor(hwnd);
    } else if (msg == WM_DPICHANGED && ta_screen.mode == TA_WINDOWED) {
        const RECT *r = (const RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right-r->left, r->bottom-r->top,
                     SWP_NOACTIVATE | SWP_NOZORDER);
        return 0;
    }
    return fb_wndproc(hwnd, msg, wp, lp);
}

static HWND ta_create_game_window(void)
{
    /* Keep client geometry in physical pixels, including on a scaled desktop. */
    HMODULE user = GetModuleHandleA("user32.dll");
    typedef HANDLE (WINAPI *ThreadDpiFn)(HANDLE);
    typedef UINT (WINAPI *DpiFn)(void);
    typedef BOOL (WINAPI *AdjustFn)(LPRECT,DWORD,BOOL,DWORD,UINT);
    ThreadDpiFn dpi = (ThreadDpiFn)GetProcAddress(user, "SetThreadDpiAwarenessContext");
    DpiFn system_dpi = (DpiFn)GetProcAddress(user, "GetDpiForSystem");
    AdjustFn adjust = (AdjustFn)GetProcAddress(user, "AdjustWindowRectExForDpi");
    if (dpi) dpi((HANDLE)(LONG_PTR)-4); /* per-monitor v2 */
    HMONITOR monitor = MonitorFromPoint((POINT){0,0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFOEXA info = {.cbSize = sizeof(info)};
    if (!GetMonitorInfoA(monitor, (MONITORINFO *)&info)) return NULL;
    ta_screen.mode = ta_mode(getenv("THIRDAGE_DISPLAY_MODE"));
    memcpy(ta_screen.device, info.szDevice, sizeof(ta_screen.device));
    DWORD style = WS_POPUP;
    RECT frame = info.rcMonitor;
    if (ta_screen.mode == TA_WINDOWED) {
        style = WS_OVERLAPPEDWINDOW;
        RECT border = {0};
        if (!adjust || !system_dpi || !adjust(&border,style,FALSE,0,system_dpi()))
            AdjustWindowRect(&border,style,FALSE);
        RECT area = info.rcWork;
        area.left -= border.left;
        area.top -= border.top;
        area.right -= border.right;
        area.bottom -= border.bottom;
        /* Leave room for the taskbar and a small drag margin on 1080p displays. */
        InflateRect(&area, -12, -12);
        frame = ta_fit(area, TA_OUTPUT_W, TA_OUTPUT_H, 0);
        frame.left += border.left;
        frame.top += border.top;
        frame.right += border.right;
        frame.bottom += border.bottom;
    }
    HWND hwnd = CreateWindowExA(WS_EX_APPWINDOW, "ThirdAgePlayer", TA_GAME_TITLE,
                                 style, frame.left, frame.top, frame.right-frame.left,
                                 frame.bottom-frame.top, NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (!hwnd) return NULL;
    ShowWindow(hwnd, SW_SHOW);
    if (ta_screen.mode != TA_WINDOWED) {
        if (GetForegroundWindow() == hwnd) ta_enter();
        ta_cover_monitor(hwnd);
    }
    return hwnd;
}

static void ta_present(HWND hwnd, HDC dc, const BITMAPINFO *bi)
{
    /* Stretching at 1080p must not block the guest's framebuffer handoff. */
    static uint32_t snapshot[sizeof(s_rgb)/sizeof(*s_rgb)];
    static RECT previous;
    RECT client;
    if (IsIconic(hwnd) || !GetClientRect(hwnd, &client) || client.right <= 0 || client.bottom <= 0)
        return;
    AcquireSRWLockShared(&s_frame_lock);
    int ready = s_fb_latched;
    if (ready) memcpy(snapshot, s_rgb, sizeof(snapshot));
#ifdef TA_NATIVE_TITLE
    static TaTitleFrame frame;
    unsigned title = ta_title_serial;
    if (title) frame = ta_latched_title;
#endif
    ReleaseSRWLockShared(&s_frame_lock);
    if (!ready) return;

    RECT dst = ta_fit(client, (int)s_fb_width, (int)s_fb_height, 1);
    if (!EqualRect(&client, &previous)) {
        PatBlt(dc, 0, 0, client.right, client.bottom, BLACKNESS);
        previous = client;
    }
    SetStretchBltMode(dc, COLORONCOLOR);
#ifdef TA_NATIVE_TITLE
    if (title && ta_title_compose(snapshot, &frame, title)) {
        BITMAPINFO native = *bi;
        native.bmiHeader.biWidth = TA_HD_W;
        native.bmiHeader.biHeight = -TA_HD_H;
        native.bmiHeader.biSizeImage = sizeof ta_title_pixels;
        StretchDIBits(dc, dst.left, dst.top, dst.right-dst.left, dst.bottom-dst.top,
                      0, 0, TA_HD_W, TA_HD_H, ta_title_pixels, &native, DIB_RGB_COLORS, SRCCOPY);
        return;
    }
#endif
    StretchDIBits(dc, dst.left, dst.top, dst.right-dst.left, dst.bottom-dst.top,
                  0, 0, (int)s_fb_width, (int)s_fb_height, snapshot, bi, DIB_RGB_COLORS, SRCCOPY);
}
#endif
#endif
