/* dump.exe: dumps the internal memory of the head unit to the SD card. It does not write to the internal memory.
   It runs from \Storage Card\Dump, started by RR_AUTORUN.mscr, and creates these files in the same folder:
     disk.bin        the whole DSK1: device: Windows, registry, StaticStore and NAND FLASH
     iNAND\          the files of the second internal disk, if present, and iNAND.txt, the list of them
     chip.bin        the raw NAND chip, including the bootloader and the boot logo, which Windows does not expose
     chip_spare.bin  for each sector of the chip, 8 spare bytes and a status byte (1: read, 0: failed)
     driver.bin      the NAND flash driver, as loaded in memory
     log.txt         the log
     attempted.txt   created when the dump starts. While it exists, the program does not run again
     done.txt        created only if every file was dumped and verified

   The raw chip needs reader.dll, which runs inside Windows. It is the last stage: if the system hangs, the previous files are
   already on the card and verified. */
#include <windows.h>
#include <stdarg.h>
#include <stdbool.h>
#include "reader.h"

#define PATH_SIZE  520
#define CHUNK      (128 * 1024)
#define KEEP_FREE  (20u << 20)    /* free space to keep on the card */
#define SETTLE_MS  15000          /* Manager.exe writes to the internal storage when it starts: wait for it */
#define KEY        L"Drivers\\DumpReader"

/* Block driver requests and structures of Windows CE (IOCTL_DISK_GETINFO, IOCTL_DISK_READ, DISK_INFO and SG_REQ). */
#define DISK_GETINFO  0x71C00
#define DISK_READ     0x75C08
typedef struct { DWORD sectors, bytes, tracks, heads, per_track, flags; } disk_t;
typedef struct { DWORD start, count, parts, error; void *callback; struct { BYTE *b; DWORD n; } part[1]; } request_t;

HANDLE WINAPI ActivateDeviceEx(LPCWSTR key, LPCVOID values, DWORD count, LPVOID unused);
BOOL WINAPI DeactivateDevice(HANDLE d);

static WCHAR folder[PATH_SIZE];
static HWND window;
static WCHAR screen[3][200];
static BYTE block[CHUNK];
static int problems;

/* ---- screen and log ---- */

static LRESULT CALLBACK handle(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_PAINT) {
        PAINTSTRUCT p;
        HDC d = BeginPaint(w, &p);
        RECT r = { 0, 0, 800, 480 };

        FillRect(d, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
        SetBkMode(d, TRANSPARENT);
        SetTextColor(d, RGB(255, 255, 255));
        for (int i = 0; i < 3; i++) {
            RECT t = { 40, 90 + i * 100, 760, 190 + i * 100 };
            DrawTextW(d, screen[i], -1, &t, DT_WORDBREAK | DT_NOPREFIX);
        }
        EndPaint(w, &p);
        return 0;
    }
    if (m == WM_ERASEBKGND)
        return 1;
    return DefWindowProcW(w, m, a, b);
}

/* lstrcpynW of Windows CE does not terminate the string when it is truncated. */
static void cut(WCHAR *to, const WCHAR *from, int room)
{
    while (--room && *from)
        *to++ = *from++;
    *to = 0;
}

/* Called for every block copied, so it also handles the pending window messages. */
static void say(int line, const WCHAR *how, ...)
{
    WCHAR s[1100];
    va_list v;
    MSG m;

    va_start(v, how);
    wvsprintfW(s, how, v);
    va_end(v);
    cut(screen[line], s, sizeof screen[0] / sizeof *s);
    InvalidateRect(window, NULL, FALSE);
    SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);    /* Manager.exe may open on top */
    while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE))
        DispatchMessageW(&m);
    UpdateWindow(window);
}

static HANDLE open_file(const WCHAR *name, DWORD to, DWORD how)
{
    WCHAR p[PATH_SIZE];

    wsprintfW(p, L"%s\\%s", folder, name);
    return CreateFileW(p, to, FILE_SHARE_READ, NULL, how, 0, NULL);
}

/* Opens and closes the file for each line, so that the log survives a power loss. */
static void record(const WCHAR *name, const WCHAR *how, ...)
{
    WCHAR s[1100];
    va_list v;
    DWORD n;
    HANDLE f = open_file(name, GENERIC_WRITE, OPEN_ALWAYS);

    if (f == INVALID_HANDLE_VALUE)
        return;
    va_start(v, how);
    wvsprintfW(s, how, v);
    va_end(v);
    if (!GetFileSize(f, NULL))
        WriteFile(f, L"\xFEFF", 2, &n, NULL);
    SetFilePointer(f, 0, NULL, FILE_END);
    WriteFile(f, s, lstrlenW(s) * sizeof *s, &n, NULL);
    WriteFile(f, L"\r\n", 4, &n, NULL);
    CloseHandle(f);
}
#define LOG L"log.txt"

static void problem(const WCHAR *what, DWORD error)
{
    problems++;
    record(LOG, L"ERROR: %s, code %u", what, (unsigned)error);
}

/* ---- verification ---- */

static DWORD checksum(DWORD crc, const BYTE *b, DWORD n)    /* CRC-32, as used by zip */
{
    static DWORD table[256];

    if (!table[1])
        for (DWORD i = 0; i < 256; i++) {
            DWORD c = i;
            for (int k = 0; k < 8; k++)
                c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1;
            table[i] = c;
        }
    for (crc = ~crc; n--; b++)
        crc = crc >> 8 ^ table[(crc ^ *b) & 255];
    return ~crc;
}

static DWORD free_space(const WCHAR *where, DWORD *total)    /* in MB */
{
    ULARGE_INTEGER l, t, tl;

    if (!GetDiskFreeSpaceExW(where, &l, &t, &tl))
        return 0;
    if (total)
        *total = (DWORD)(t.QuadPart >> 20);
    return (DWORD)(l.QuadPart >> 20);
}

/* Reads the file back from the card and compares it with the data read from the head unit. */
static bool verify(const WCHAR *name, DWORD size, DWORD crc)
{
    HANDLE f = open_file(name, GENERIC_READ, OPEN_EXISTING);
    DWORD n, read_bytes = 0, c = 0;

    if (f == INVALID_HANDLE_VALUE)
        return false;
    while (ReadFile(f, block, CHUNK, &n, NULL) && n) {
        c = checksum(c, block, n);
        read_bytes += n;
        say(1, L"Verifying %s: %u of %u MB", name, (unsigned)(read_bytes >> 20), (unsigned)(size >> 20));
    }
    CloseHandle(f);
    return read_bytes == size && c == crc;
}

static void finished(const WCHAR *name, DWORD size, DWORD crc, DWORD bad, DWORD started)
{
    bool correct = verify(name, size, crc);

    record(LOG, L"%s: %u bytes, CRC %08X, %u unreadable sectors, %u s, %s", name, (unsigned)size, (unsigned)crc,
          (unsigned)bad, (unsigned)((GetTickCount() - started) / 1000), correct ? L"verified" : L"VERIFICATION FAILED");
    if (!correct || bad)
        problems++;
}

/* ---- internal disk ---- */

static bool read_disk(HANDLE d, DWORD sector, DWORD count, DWORD bytes, BYTE *b)
{
    request_t p = { sector, count, 1, 0, NULL, { { b, count * bytes } } };
    DWORD n;

    return DeviceIoControl(d, DISK_READ, &p, sizeof p, NULL, 0, &n, NULL) != 0;
}

static void copy_disk(void)
{
    HANDLE d, f;
    DWORD n, crc = 0, bad = 0, started = GetTickCount(), at_once, done_sectors = 0;
    disk_t t = { 0 };

    say(0, L"Stage 1 of 3: Windows and the internal disks");
    d = CreateFileW(L"DSK1:", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (d == INVALID_HANDLE_VALUE) {
        problem(L"DSK1: did not open", GetLastError());
        return;
    }
    if (!DeviceIoControl(d, DISK_GETINFO, NULL, 0, &t, sizeof t, &n, NULL) || !t.sectors || !t.bytes || CHUNK % t.bytes) {
        problem(L"DSK1: did not report its size", GetLastError());
        CloseHandle(d);
        return;
    }
    record(LOG, L"DSK1: %u sectors of %u bytes", (unsigned)t.sectors, (unsigned)t.bytes);
    if (t.sectors / 1024 * (t.bytes / 512) >= 0x2000) {    /* 4 GB, the limit of a file on FAT32 */
        problem(L"DSK1: is too large", 0);
        CloseHandle(d);
        return;
    }
    f = open_file(L"disk.bin", GENERIC_READ, OPEN_EXISTING);
    n = f == INVALID_HANDLE_VALUE ? 0 : GetFileSize(f, NULL);
    if (f != INVALID_HANDLE_VALUE)
        CloseHandle(f);
    if (n == t.sectors * t.bytes) {    /* left by a previous run that failed at a later stage */
        record(LOG, L"disk.bin: already on the card, complete size");
        CloseHandle(d);
        return;
    }
    at_once = CHUNK / t.bytes;
    if (free_space(folder, NULL) < t.sectors / 1024 * t.bytes / 1024 + (KEEP_FREE >> 20)) {
        problem(L"not enough space on the card for DSK1:", 0);
        CloseHandle(d);
        return;
    }
    f = open_file(L"disk.bin", GENERIC_WRITE, CREATE_ALWAYS);
    for (DWORD s = 0; f != INVALID_HANDLE_VALUE && s < t.sectors; s += at_once) {
        DWORD q = t.sectors - s < at_once ? t.sectors - s : at_once;

        if (!read_disk(d, s, q, t.bytes, block))
            for (DWORD i = 0; i < q; i++)    /* one by one, to lose only the unreadable ones */
                if (!read_disk(d, s + i, 1, t.bytes, block + i * t.bytes)) {
                    FillMemory(block + i * t.bytes, t.bytes, 0xFF);
                    if (bad++ < 200)
                        record(LOG, L"sector %u unreadable, code %u", (unsigned)(s + i), (unsigned)GetLastError());
                }
        if (!WriteFile(f, block, q * t.bytes, &n, NULL) || n != q * t.bytes)
            break;
        crc = checksum(crc, block, n);
        done_sectors += q;
        if (s / at_once % 8 == 0)
            say(1, L"Copying: %u of %u MB", (unsigned)(done_sectors / 1024 * t.bytes / 1024),
                (unsigned)(t.sectors / 1024 * t.bytes / 1024));
    }
    if (done_sectors < t.sectors)
        problem(L"the dump of DSK1: was interrupted", GetLastError());
    if (f != INVALID_HANDLE_VALUE)
        CloseHandle(f);
    CloseHandle(d);
    finished(L"disk.bin", done_sectors * t.bytes, crc, bad, started);
}

/* ---- second internal disk, file by file ---- */

static DWORD files, megabytes;

static bool copy_file(const WCHAR *from, const WCHAR *name)
{
    HANDLE o = CreateFileW(from, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL), f;
    DWORD n, g, crc = 0, size = 0;
    bool correct;

    if (o == INVALID_HANDLE_VALUE)
        return false;
    f = open_file(name, GENERIC_WRITE, CREATE_ALWAYS);
    correct = f != INVALID_HANDLE_VALUE;
    while (correct && (correct = ReadFile(o, block, CHUNK, &n, NULL) != 0) && n) {
        correct = WriteFile(f, block, n, &g, NULL) && g == n;
        crc = checksum(crc, block, n);
        size += n;
        say(1, L"Copying: %s", name);
    }
    CloseHandle(o);
    if (f != INVALID_HANDLE_VALUE)
        CloseHandle(f);
    files++;
    megabytes += size >> 20;
    return correct && verify(name, size, crc);
}

static void copy_folder(const WCHAR *from, const WCHAR *name, int depth)
{
    WCHAR p[PATH_SIZE], *q;
    WIN32_FIND_DATAW a;
    HANDLE h;

    if (depth > 12 || !(q = (WCHAR *)LocalAlloc(LMEM_FIXED, 2 * PATH_SIZE * sizeof *q)))
        return;
    wsprintfW(p, L"%s\\%s", folder, name);
    CreateDirectoryW(p, NULL);
    wsprintfW(p, L"%s\\*", from);
    h = FindFirstFileW(p, &a);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!lstrcmpW(a.cFileName, L".") || !lstrcmpW(a.cFileName, L"..") ||
                lstrlenW(folder) + lstrlenW(name) + lstrlenW(a.cFileName) + 3 > PATH_SIZE)
                continue;
            wsprintfW(q, L"%s\\%s", from, a.cFileName);
            wsprintfW(q + PATH_SIZE, L"%s\\%s", name, a.cFileName);
            if (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                record(L"iNAND.txt", L"%s\\", q);
                copy_folder(q, q + PATH_SIZE, depth + 1);
            } else {
                bool room = !a.nFileSizeHigh && free_space(folder, NULL) > (a.nFileSizeLow >> 20) + (KEEP_FREE >> 20);
                bool copied = room && copy_file(q, q + PATH_SIZE);

                record(L"iNAND.txt", L"%s\t%u\t%s", q, (unsigned)a.nFileSizeLow,
                       copied ? L"copied" : room ? L"FAILED" : L"not enough space");
                if (!copied)
                    problems++;
            }
        } while (FindNextFileW(h, &a));
        FindClose(h);
    }
    LocalFree(q);
}

static void copy_inand(void)
{
    DWORD total = 0, left;

    say(0, L"Stage 2 of 3: second internal disk");
    if (GetFileAttributesW(L"\\iNAND") == 0xFFFFFFFF) {
        record(LOG, L"iNAND: not present");
        return;
    }
    left = free_space(L"\\iNAND", &total);
    record(LOG, L"iNAND: %u MB, %u MB free", (unsigned)total, (unsigned)left);
    copy_folder(L"\\iNAND", L"iNAND", 0);
    record(LOG, L"iNAND: %u files, about %u MB", (unsigned)files, (unsigned)megabytes);
}

/* ---- raw chip ---- */

static bool ask(HANDLE d, DWORD what, DWORD where, void *b, DWORD n)
{
    DWORD done = 0;

    return DeviceIoControl(d, what, &where, sizeof where, b, n, &done, NULL) && done == n;
}

/* The address of the read function is only valid for the known version of the driver. */
static bool driver_is_known(HANDLE d)
{
    static BYTE b[DRIVER_SIZE];
    HANDLE f;
    DWORD n, crc;

    if (!ask(d, READ_MEMORY, DRIVER, b, sizeof b)) {
        problem(L"the NAND driver is not at the expected address", GetLastError());
        return false;
    }
    f = open_file(L"driver.bin", GENERIC_WRITE, CREATE_ALWAYS);
    if (f != INVALID_HANDLE_VALUE) {
        WriteFile(f, b, sizeof b, &n, NULL);
        CloseHandle(f);
    }
    ZeroMemory(b + 0x4, 4);    /* the three timestamps */
    ZeroMemory(b + 0x5BF0, 20);
    ZeroMemory(b + 0x126B4, 4);
    crc = checksum(0, b, sizeof b);
    record(LOG, L"NAND driver: CRC %08X", (unsigned)crc);
    if (crc != DRIVER_CRC)
        problem(L"unknown NAND driver version: the chip was not read", 0);
    return crc == DRIVER_CRC;
}

/* The read function of the driver handles one sector at a time. When FLASH_WHOLE is 1, as on V1.76, sector 0 is the first one of
   the chip. When it is 0, the driver adds FLASH_START, so the offset is subtracted here. */
static void copy_chip(HANDLE d)
{
    static BYTE one[MAX_SECTOR + TRAILER], spare[CHUNK / 512 * TRAILER];
    struct { DWORD kind, blocks, per_block; WORD sectors, bytes; } t;
    DWORD start, whole, total, at_once, crc = 0, spare_crc = 0, bad = 0, n, k, done_sectors = 0, started = GetTickCount();
    HANDLE f, m;

    if (!ask(d, READ_MEMORY, FLASH_INFO, &t, sizeof t) || !ask(d, READ_MEMORY, FLASH_START, &start, sizeof start) ||
        !ask(d, READ_MEMORY, FLASH_WHOLE, &whole, sizeof whole)) {
        problem(L"the chip geometry could not be read", GetLastError());
        return;
    }
    record(LOG, L"chip: type %u, %u blocks of %u bytes, %u sectors of %u bytes; %u reserved blocks, whole %u", (unsigned)t.kind,
          (unsigned)t.blocks, (unsigned)t.per_block, t.sectors, t.bytes, (unsigned)start, (unsigned)whole);
    total = t.blocks * t.sectors;
    if (start > t.blocks || !total || total > 0x80000 || t.bytes < 512 || t.bytes > MAX_SECTOR || CHUNK % t.bytes) {
        problem(L"unsupported chip geometry", 0);
        return;
    }
    if (free_space(folder, NULL) < total / 1024 * t.bytes / 1024 + (KEEP_FREE >> 20)) {
        problem(L"not enough space on the card for the chip", 0);
        return;
    }
    at_once = CHUNK / t.bytes;
    start = whole ? 0 : start * t.sectors;
    f = open_file(L"chip.bin", GENERIC_WRITE, CREATE_ALWAYS);
    m = open_file(L"chip_spare.bin", GENERIC_WRITE, CREATE_ALWAYS);
    for (DWORD s = 0; f != INVALID_HANDLE_VALUE && m != INVALID_HANDLE_VALUE && s < total; s += at_once) {
        DWORD q = total - s < at_once ? total - s : at_once;

        for (k = 0; k < q && ask(d, READ_SECTOR, s + k - start, one, t.bytes + TRAILER); k++) {
            CopyMemory(block + k * t.bytes, one, t.bytes);
            CopyMemory(spare + k * TRAILER, one + t.bytes, TRAILER);
            bad += !one[t.bytes + SPARE];
        }
        if (k < q || !WriteFile(f, block, q * t.bytes, &n, NULL) || n != q * t.bytes ||
            !WriteFile(m, spare, q * TRAILER, &n, NULL) || n != q * TRAILER)
            break;
        crc = checksum(crc, block, q * t.bytes);
        spare_crc = checksum(spare_crc, spare, q * TRAILER);
        done_sectors += q;
        if (s / at_once % 64 == 0) {    /* every 8 MB, starting with the bootloader */
            FlushFileBuffers(f);
            FlushFileBuffers(m);
        }
        if (s / at_once % 8 == 0)
            say(1, L"Copying: %u of %u MB", (unsigned)(done_sectors / 1024 * t.bytes / 1024), (unsigned)(total / 1024 * t.bytes / 1024));
    }
    if (done_sectors < total)
        problem(L"the dump of the chip was interrupted", GetLastError());
    if (f != INVALID_HANDLE_VALUE)
        CloseHandle(f);
    if (m != INVALID_HANDLE_VALUE)
        CloseHandle(m);
    record(LOG, L"chip: %u unreadable sectors (erased or defective)", (unsigned)bad);    /* some are expected */
    finished(L"chip.bin", done_sectors * t.bytes, crc, 0, started);
    finished(L"chip_spare.bin", done_sectors * TRAILER, spare_crc, 0, started);
}

/* Loads reader.dll in the device manager. The registry key is volatile: it is kept in RAM and never reaches the internal memory. */
static HANDLE load_reader(void)
{
    static const WCHAR PREFIX[] = L"RDR";
    WCHAR dll[PATH_SIZE];
    DWORD one = 1, is_new;
    HANDLE h = NULL;
    HKEY k;
    LONG e = RegCreateKeyExW(HKEY_LOCAL_MACHINE, KEY, 0, NULL, REG_OPTION_VOLATILE, 0, NULL, &k, &is_new);

    if (e) {
        problem(L"the registry key of reader.dll was not created", (DWORD)e);
        return NULL;
    }
    wsprintfW(dll, L"%s\\reader.dll", folder);
    RegSetValueExW(k, L"Dll", 0, REG_SZ, (const BYTE *)dll, (lstrlenW(dll) + 1) * sizeof *dll);
    RegSetValueExW(k, L"Prefix", 0, REG_SZ, (const BYTE *)PREFIX, sizeof PREFIX);
    RegSetValueExW(k, L"Index", 0, REG_DWORD, (const BYTE *)&one, sizeof one);
    RegCloseKey(k);
    h = ActivateDeviceEx(KEY, NULL, 0, NULL);
    if (!h)
        problem(L"reader.dll was not loaded", GetLastError());
    return h;
}

static void copy_from_inside(void)
{
    HANDLE reader, d;

    say(0, L"Stage 3 of 3: raw chip, with the bootloader and the boot logo");
    say(1, L"Preparing");
    reader = load_reader();
    if (reader) {
        d = CreateFileW(L"RDR1:", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (d == INVALID_HANDLE_VALUE) {
            problem(L"reader.dll did not respond", GetLastError());
        } else {
            if (driver_is_known(d))
                copy_chip(d);
            CloseHandle(d);
        }
        DeactivateDevice(reader);
    }
    RegDeleteKeyW(HKEY_LOCAL_MACHINE, KEY);
}

/* ---- startup ---- */

static bool exists(const WCHAR *name)
{
    HANDLE f = open_file(name, GENERIC_READ, OPEN_EXISTING);

    if (f == INVALID_HANDLE_VALUE)
        return false;
    CloseHandle(f);
    return true;
}

static bool prepare(HINSTANCE program)
{
    static const WCHAR CARD[] = L"\\Storage Card\\";
    WCHAR started[sizeof CARD / sizeof *CARD], *p;
    WNDCLASSW c;

    CreateMutexW(NULL, FALSE, L"MemoryDump");
    if (GetLastError() == ERROR_ALREADY_EXISTS)
        return false;
    GetModuleFileNameW(NULL, folder, PATH_SIZE);
    for (p = folder + lstrlenW(folder); p > folder && *p != L'\\';)
        p--;
    *p = 0;
    cut(started, folder, sizeof CARD / sizeof *CARD);
    if (lstrcmpiW(started, CARD))    /* never write outside the card */
        return false;
    if (exists(L"done.txt") || exists(L"attempted.txt"))
        return false;
    ZeroMemory(&c, sizeof c);
    c.lpfnWndProc = handle;
    c.hInstance = program;
    c.lpszClassName = L"MemoryDump";
    RegisterClassW(&c);
    window = CreateWindowExW(WS_EX_TOPMOST, c.lpszClassName, L"Memory dump", WS_POPUP | WS_VISIBLE, 0, 0, 800, 480,
                             NULL, NULL, program, NULL);
    SetForegroundWindow(window);
    return window != NULL;
}

int WINAPI WinMain(HINSTANCE program, HINSTANCE previous, LPWSTR command, int show_mode)
{
    DWORD started = GetTickCount();
    MSG m;

    (void)previous; (void)command; (void)show_mode;
    if (!prepare(program))
        return 0;
    record(LOG, L"==== started, %u MB free on the card ====", (unsigned)free_space(folder, NULL));
    say(2, L"Do not turn off the ignition until \"Finished\" appears.");
    for (DWORD t = GetTickCount(); GetTickCount() - t < SETTLE_MS; Sleep(500))
        say(0, L"Waiting for the head unit to finish starting");
    record(L"attempted.txt", L"Delete this file to run the dump again.");
    copy_disk();
    copy_inand();
    copy_from_inside();
    record(LOG, L"==== ended after %u s, %u errors ====", (unsigned)((GetTickCount() - started) / 1000), (unsigned)problems);
    if (!problems)
        record(L"done.txt", L"All files dumped and verified.");
    say(0, problems ? L"Finished with errors" : L"Finished");
    say(1, problems ? L"See log.txt on the card." : L"The internal memory was dumped and verified.");
    say(2, L"The ignition can be turned off.");
    while (GetMessageW(&m, NULL, 0, 0) > 0)
        DispatchMessageW(&m);
    return 0;
}
