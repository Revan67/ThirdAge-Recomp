// Bounded host read-ahead for the Eregion opening. The secondary handle
// has its own file position. No guest memory, events or completion state.
static DWORD WINAPI thirdage_prime_disc(void *context)
{
    HANDLE file = context;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(file,&size)) { CloseHandle(file); return 0; }
    int audio = size.QuadPart == 152436736;
    if (!audio && size.QuadPart != 91947008) { CloseHandle(file); return 0; }
    unsigned char *page = HeapAlloc(GetProcessHeap(), 0, 256 * 1024);
    if (page) {
        // 64 KiB archive blocks observed at the opening, including the second audio stream.
        const unsigned start[] = {audio ? 256 : 24, 1871};
        const unsigned count[] = {audio ? 128 : 16, 8};
        for (unsigned i=0; i<(audio ? 2u : 1u); ++i) {
            LARGE_INTEGER pos;
            pos.QuadPart = (LONGLONG)start[i] * 65536;
            if (!SetFilePointerEx(file, pos, NULL, FILE_BEGIN)) break;
            for (unsigned n=0; n<count[i]; n+=4) {
                DWORD got;
                if (!ReadFile(file, page, 256*1024, &got, NULL) || got!=256*1024) break;
            }
        }
        HeapFree(GetProcessHeap(), 0, page);
    }
    CloseHandle(file);
    return 0;
}

static int thirdage_disc_archive(const char *disc, ULONG DesiredAccess, ULONG CreateDisposition)
{
    if (disc && !_strnicmp(disc, "\\??\\", 4)) disc += 4;
    if (disc && !_strnicmp(disc, "D:\\", 3)) {
        const char *target = xbox_LookupSymbolicLink("\\??\\D:");
        disc = target && (!_stricmp(target, "\\Device\\CdRom0") ||
                          !_stricmp(target, "\\Device\\CdRom0\\")) ? disc + 2 : NULL;
    } else if (disc && !_strnicmp(disc, "\\Device\\CdRom0\\", 15)) {
        disc += 14;
    } else {
        disc = NULL;
    }
    return disc && CreateDisposition == XBOX_FILE_OPEN &&
        DesiredAccess == (XBOX_GENERIC_READ | XBOX_SYNCHRONIZE | XBOX_FILE_READ_ATTRIBUTES) &&
        (!_stricmp(disc, "\\Data\\Game\\e01c\\e01c01.sas") ||
         !_stricmp(disc, "\\Data\\Game\\e01c\\e01c01.scx"));
}

static void thirdage_read_ahead(HANDLE h)
{
    HANDLE reader = ReOpenFile(h, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE |
                               FILE_SHARE_DELETE, 0);
    if (reader != INVALID_HANDLE_VALUE &&
        !QueueUserWorkItem(thirdage_prime_disc, reader, WT_EXECUTEDEFAULT))
        CloseHandle(reader);
}
