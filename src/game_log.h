/* Opt-in session logging for both builds. The launcher supplies
 * an unused path under the working directory's logs folder. No console, pipe,
 * asynchronous process reader or user-installed runtime is required. */
#pragma once
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <fcntl.h>
#include <io.h>
#include <wchar.h>

#ifndef TA_LOG_LIMIT
#define TA_LOG_LIMIT (8 * 1024 * 1024)
#endif
static HANDLE ta_log_handle = INVALID_HANDLE_VALUE;
static volatile LONG ta_logging_fault;
static LPTOP_LEVEL_EXCEPTION_FILTER ta_prior_filter;
static uintptr_t ta_image;
static DWORD ta_image_size;

static char *ta_log_text(char *p, const char *text)
{
    while (*text) *p++ = *text++;
    return p;
}

static char *ta_log_hex(char *p, uintptr_t n, unsigned digits)
{
    p = ta_log_text(p, "0x");
    while (digits) *p++ = "0123456789ABCDEF"[(n >> (--digits * 4)) & 15];
    return p;
}

/* The guest's vectored handlers run first. No locks, symbol queries, heap
 * allocations or reads of faulting memory are needed in this last-chance path. */
static LONG WINAPI ta_log_unhandled(EXCEPTION_POINTERS *ep)
{
    if (InterlockedExchange(&ta_logging_fault, 1) == 0) {
        EXCEPTION_RECORD *r = ep->ExceptionRecord;
        char line[256], *p = ta_log_text(line, "\n[FATAL] code=");
        p = ta_log_hex(p, r->ExceptionCode, 8);
        p = ta_log_hex(ta_log_text(p, " thread="), GetCurrentThreadId(), 8);
        uintptr_t rva = (uintptr_t)r->ExceptionAddress - ta_image;
        if (rva < ta_image_size)
            p = ta_log_hex(ta_log_text(p, " game_rva="), rva, 8);
        else
            p = ta_log_text(p, " outside_game_image");
        if ((r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION ||
             r->ExceptionCode == EXCEPTION_IN_PAGE_ERROR) && r->NumberParameters >= 2) {
            ULONG_PTR op = r->ExceptionInformation[0];
            p = ta_log_text(p, op == 0 ? " read=" : op == 1 ? " write=" :
                               op == 8 ? " execute=" : " address=");
            p = ta_log_hex(p, r->ExceptionInformation[1], 16);
        }
        *p++ = '\n';
        DWORD wrote;
        WriteFile(ta_log_handle, line, (DWORD)(p-line), &wrote, NULL);
        FlushFileBuffers(ta_log_handle);
    }
    return ta_prior_filter ? ta_prior_filter(ep) : EXCEPTION_CONTINUE_SEARCH;
}

static int ta_log_valid(const wchar_t *path)
{
    static wchar_t dir[32768];
    DWORD n = GetCurrentDirectoryW(32768, dir);
    if (!n || n >= 32760 || _wcsnicmp(dir, path, n)) return 0;
    const wchar_t *name = path + n;
    if (dir[n-1] != L'\\' && *name++ != L'\\') return 0;
    if (_wcsnicmp(name, L"logs\\game-", 10)) return 0;
    wcscpy(dir+n, dir[n-1] == L'\\' ? L"logs" : L"\\logs");
    DWORD attrs = GetFileAttributesW(dir);
    if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY) ||
        (attrs & FILE_ATTRIBUTE_REPARSE_POINT)) return 0;
    name += 10;
    size_t len = wcsspn(name, L"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_");
    return len && len <= 150 && !_wcsicmp(name+len, L".log");
}

/* Both CRT descriptors refer to the same file pointer. Resetting only this
 * process's newly created file leaves the stream attached even under load.
 * The cap is sampled, allowing a brief overshoot between checks. */
static void ta_log_check_limit(void)
{
    LARGE_INTEGER size, start = {0};
    if (GetFileSizeEx(ta_log_handle, &size) && size.QuadPart >= TA_LOG_LIMIT &&
        !InterlockedCompareExchange(&ta_logging_fault, 0, 0) &&
        SetFilePointerEx(ta_log_handle, start, NULL, FILE_BEGIN) &&
        SetEndOfFile(ta_log_handle)) {
        const char notice[] = "[game] Older output discarded at log limit.\n";
        DWORD wrote;
        WriteFile(ta_log_handle, notice, sizeof(notice)-1, &wrote, NULL);
    }
}

static DWORD WINAPI ta_log_monitor(void *unused)
{
    (void)unused;
    while (!InterlockedCompareExchange(&ta_logging_fault, 0, 0)) {
        Sleep(500);
        ta_log_check_limit();
    }
    return 0;
}

static void ta_game_log_start(void)
{
    static wchar_t path[32768];
    DWORD count = GetEnvironmentVariableW(L"THIRDAGE_GAME_LOG", path, 32768);
    if (!count || count >= 32768 || ta_log_handle != INVALID_HANDLE_VALUE ||
        !ta_log_valid(path)) return;

    HANDLE file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    /* No console is attached in the packaged GUI. Give the CRT valid standard
     * streams before duplicating our already-opened, exclusive file. */
    if ((_fileno(stdout) < 0 && !_wfreopen(L"NUL", L"wb", stdout)) ||
        (_fileno(stderr) < 0 && !_wfreopen(L"NUL", L"wb", stderr))) {
        CloseHandle(file);
        return;
    }
    int fd = _open_osfhandle((intptr_t)file, _O_WRONLY | _O_BINARY);
    if (fd < 0) { CloseHandle(file); return; }
    if (_dup2(fd, _fileno(stdout)) || _dup2(fd, _fileno(stderr))) {
        _close(fd);
        return;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    ta_log_handle = file;
    /* _dup2 also publishes process-wide Win32 standard handles. Keep the
     * GUI host console-free: only the CRT streams should own the new file.
     * Leaving these handles visible can trigger late console writes during
     * DLL teardown after the logging runtime has unloaded. */
    SetStdHandle(STD_OUTPUT_HANDLE, NULL);
    SetStdHandle(STD_ERROR_HANDLE, NULL);
    ta_image = (uintptr_t)GetModuleHandleW(NULL);
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)ta_image;
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(ta_image + dos->e_lfanew);
    ta_image_size = nt->OptionalHeader.SizeOfImage;
    ta_prior_filter = SetUnhandledExceptionFilter(ta_log_unhandled);
    HANDLE thread = CreateThread(NULL, 0, ta_log_monitor, NULL, 0, NULL);
    if (thread) CloseHandle(thread);
    fprintf(stderr, "[game] Native log active, pid=%lu, cap=%u bytes\n",
            (unsigned long)GetCurrentProcessId(), (unsigned)TA_LOG_LIMIT);
}
