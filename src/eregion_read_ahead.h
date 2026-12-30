// Bounded host read-ahead for the Eregion opening. The secondary handle
// has its own file position. No guest memory, events or completion state.
static DWORD WINAPI thirdage_prime_disc(void *context)
{
    HANDLE file = context;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(file,&size)) { CloseHandle(file); return 0; }
    // Block indices are 64 KiB. Each count is a multiple of four so
    // every read below is an aligned 256 KiB page. Only the private reader
    // seeks. The kernel still services the game's original requests.
    typedef struct { unsigned start, count; } Span;
    static const Span scene[] = {{24,16}};
    static const Span sound[] = {{256,128},{1871,8},{619,4}};
    // Shared speech, combat and reward streams. In particular, the first
    // Orc victory alternates between blocks 5131-5132 and 6245-6250.
    // Warm 45 MiB in the OS file cache with a single reusable buffer.
    static const Span combat[] = {
        {8928,32},{9088,32},{9456,32},{9728,96},{10720,32},
        {5072,208},{5376,144},{6128,144}
    };
    const Span *ranges;
    unsigned count;
    if (size.QuadPart == 91947008) {
        ranges=scene; count=sizeof(scene)/sizeof(scene[0]);
    } else if (size.QuadPart == 152436736) {
        ranges=sound; count=sizeof(sound)/sizeof(sound[0]);
    } else if (size.QuadPart == 751861760) {
        ranges=combat; count=sizeof(combat)/sizeof(combat[0]);
    } else { CloseHandle(file); return 0; }

    const DWORD bytes=256*1024;
    unsigned char *page = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (page) {
        unsigned pages=0;
        for (unsigned i=0; i<count; ++i) {
            LARGE_INTEGER pos;
            pos.QuadPart = (LONGLONG)ranges[i].start * 65536;
            if (!SetFilePointerEx(file, pos, NULL, FILE_BEGIN)) break;
            for (unsigned n=0; n<ranges[i].count; n+=4) {
                DWORD got;
                if (!ReadFile(file, page, bytes, &got, NULL) || got!=bytes) break;
                ++pages;
            }
        }
        HeapFree(GetProcessHeap(), 0, page);
        if (ranges==combat)
            fprintf(stderr,"[pacing] shared sound read-ahead pages=%u\n",pages);
    }
    CloseHandle(file);
    return 0;
}

enum { TA_DISC_DIRECT, TA_DISC_PRIME, TA_DISC_CACHE };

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
    if (!disc || CreateDisposition != XBOX_FILE_OPEN ||
        DesiredAccess != (XBOX_GENERIC_READ | XBOX_SYNCHRONIZE | XBOX_FILE_READ_ATTRIBUTES))
        return TA_DISC_DIRECT;

    if (!_stricmp(disc, "\\Data\\Game\\globscen.sas") ||
        !_stricmp(disc, "\\Data\\Game\\e01c\\e01c01.sas") ||
        !_stricmp(disc, "\\Data\\Game\\e01c\\e01c01.scx"))
        return TA_DISC_PRIME;

    if (!_stricmp(disc, "\\Data\\Game\\globscen.scx"))
        return TA_DISC_CACHE;
    return TA_DISC_DIRECT;
}

static void thirdage_read_ahead(HANDLE h)
{
    HANDLE reader = ReOpenFile(h, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE |
                               FILE_SHARE_DELETE, 0);
    if (reader != INVALID_HANDLE_VALUE &&
        !QueueUserWorkItem(thirdage_prime_disc, reader, WT_EXECUTEDEFAULT))
        CloseHandle(reader);
}
