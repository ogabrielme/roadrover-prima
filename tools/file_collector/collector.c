/* collector.exe: copies the files of the internal storage and records the state of the system. It does not write to the internal
   storage. It runs from \Storage Card\Collector, started by RR_AUTORUN.mscr, and creates these files in the same folder:
     info.txt        Windows version, display, memory, disks, open windows and processes
     tree.txt        every file and folder, with size and attributes
     registry.txt    HKEY_LOCAL_MACHINE and HKEY_CURRENT_USER
     StaticStore\    copy of \StaticStore
     NAND FLASH\     copy of \NAND FLASH
     Windows\        copy of the readable files of \Windows. Modules stored in ROM cannot be copied
     errors.txt      what was not read or copied, and the totals
     done.txt        created at the end. While it exists, the program does not run again */
#include <windows.h>
#include <stdarg.h>
#include <stdbool.h>

#define PATH_SIZE   520
#define TOTAL_LIMIT (450u << 20)     /* bytes copied */
#define FILE_LIMIT  (64u << 20)      /* larger files are skipped */
#define TREE_LIMIT  60000            /* lines of tree.txt */
#define MAX_DEPTH   16
#define SETTLE_MS   15000            /* Manager.exe writes to the internal storage when it starts: wait for it */

#ifndef FILE_ATTRIBUTE_TEMPORARY
#define FILE_ATTRIBUTE_TEMPORARY 0x100
#endif
#define GET_PLATFORM_TYPE 257
#define GET_OEM_INFO      258

static WCHAR folder[PATH_SIZE];
static WCHAR from[PATH_SIZE], to[PATH_SIZE];    /* current paths, extended and truncated in place during the recursion */
static WCHAR key_path[PATH_SIZE];
static HANDLE info, errors;
static HWND window;
static WCHAR screen[3][200];
static DWORD copied, failed, total_bytes, lines;

/* ---- text ---- */

/* lstrcpynW of Windows CE does not terminate the string when it is truncated. */
static void cut(WCHAR *out, const WCHAR *in, int room)
{
    while (--room && *in)
        *out++ = *in++;
    *out = 0;
}

static void write_text(HANDLE f, const WCHAR *s)
{
    DWORD n;

    if (f != INVALID_HANDLE_VALUE)
        WriteFile(f, s, lstrlenW(s) * sizeof *s, &n, NULL);
}

static void print(HANDLE f, const WCHAR *how, ...)
{
    WCHAR s[1100];    /* wvsprintfW writes up to 1024 characters */
    va_list v;

    va_start(v, how);
    wvsprintfW(s, how, v);
    va_end(v);
    write_text(f, s);
}

static HANDLE create(const WCHAR *name)    /* UTF-16 with byte order mark */
{
    WCHAR p[PATH_SIZE];
    HANDLE f;

    wsprintfW(p, L"%s\\%s", folder, name);
    f = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    write_text(f, L"\xFEFF");
    return f;
}

/* Appends "\name" to a path. Returns the previous length, or -1 if it does not fit. */
static int extend(WCHAR *path, const WCHAR *name)
{
    int n = lstrlenW(path), slash = n && path[n - 1] != L'\\';

    if (n + slash + lstrlenW(name) + 3 > PATH_SIZE)    /* leaves room for "\*" */
        return -1;
    if (slash)
        path[n] = L'\\';
    lstrcpyW(path + n + slash, name);
    return n;
}

/* ---- screen ---- */

static LRESULT CALLBACK handle(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_PAINT) {
        PAINTSTRUCT p;
        HDC d = BeginPaint(w, &p);
        RECT r;

        GetClientRect(w, &r);
        FillRect(d, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
        SetBkMode(d, TRANSPARENT);
        SetTextColor(d, RGB(255, 255, 255));
        for (int i = 0; i < 3; i++) {
            RECT t = { 40, 60 + i * 100, r.right - 40, 160 + i * 100 };
            DrawTextW(d, screen[i], -1, &t, DT_WORDBREAK | DT_NOPREFIX);
        }
        EndPaint(w, &p);
        return 0;
    }
    if (m == WM_ERASEBKGND)
        return 1;
    return DefWindowProcW(w, m, a, b);
}

/* Called for every file copied, so it also handles the pending window messages. */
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

/* ---- info.txt ---- */

static BOOL CALLBACK list_window(HWND w, LPARAM unused)
{
    WCHAR class_name[128] = L"", title[128] = L"";
    DWORD process = 0;
    RECT r = { 0, 0, 0, 0 };

    (void)unused;
    GetClassNameW(w, class_name, 128);
    GetWindowTextW(w, title, 128);
    GetWindowRect(w, &r);
    GetWindowThreadProcessId(w, &process);
    print(info, L"  %08X process %08X %s class \"%s\" title \"%s\" (%d,%d)-(%d,%d)\r\n", (unsigned)(UINT_PTR)w, (unsigned)process,
          IsWindowVisible(w) ? L"visible" : L"hidden", class_name, title, (int)r.left, (int)r.top, (int)r.right, (int)r.bottom);
    return TRUE;
}

/* toolhelp.dll is loaded at run time: the executable only imports coredll.dll. */
typedef struct {
    DWORD size, usage, process, heap, module, threads, parent;
    LONG priority;
    DWORD flags;
    WCHAR name[MAX_PATH];
    DWORD base, access_key;
} process_t;

static void list_processes(void)
{
    HMODULE dll = LoadLibraryW(L"toolhelp.dll");
    HANDLE (WINAPI *snapshot)(DWORD, DWORD);
    BOOL (WINAPI *first)(HANDLE, process_t *), (WINAPI *next)(HANDLE, process_t *), (WINAPI *close)(HANDLE);
    static process_t p;
    HANDLE s;

    print(info, L"\r\n[Processes]\r\n");
    if (!dll)
        return;
    snapshot = (HANDLE (WINAPI *)(DWORD, DWORD))(void *)GetProcAddressW(dll, L"CreateToolhelp32Snapshot");
    first = (BOOL (WINAPI *)(HANDLE, process_t *))(void *)GetProcAddressW(dll, L"Process32First");
    next = (BOOL (WINAPI *)(HANDLE, process_t *))(void *)GetProcAddressW(dll, L"Process32Next");
    close = (BOOL (WINAPI *)(HANDLE))(void *)GetProcAddressW(dll, L"CloseToolhelp32Snapshot");
    if (!snapshot || !first || !next || !close)
        return;
    s = snapshot(2, 0);    /* TH32CS_SNAPPROCESS */
    if (s == INVALID_HANDLE_VALUE)
        return;
    p.size = sizeof p;
    for (BOOL more = first(s, &p); more; more = next(s, &p))
        print(info, L"  %08X threads %u base %08X %s\r\n", (unsigned)p.process, (unsigned)p.threads, (unsigned)p.base, p.name);
    close(s);
}

static void collect_info(void)
{
    static const WCHAR *const DISKS[] = { L"\\", L"\\StaticStore", L"\\NAND FLASH", L"\\ResidentFlash", L"\\iNAND", L"\\Storage Card",
                                          L"\\USB Disk" };
    OSVERSIONINFOW v;
    SYSTEM_INFO s;
    MEMORYSTATUS m;
    WCHAR t[256];
    HDC d;

    info = create(L"info.txt");
    print(info, L"[System]\r\n");
    v.dwOSVersionInfoSize = sizeof v;
    if (GetVersionExW(&v))
        print(info, L"  Windows CE %u.%u build %u\r\n", (unsigned)v.dwMajorVersion, (unsigned)v.dwMinorVersion, (unsigned)v.dwBuildNumber);
    t[0] = 0;
    if (SystemParametersInfoW(GET_OEM_INFO, sizeof t / sizeof *t, t, 0))
        print(info, L"  OEM: %s\r\n", t);
    t[0] = 0;
    if (SystemParametersInfoW(GET_PLATFORM_TYPE, sizeof t / sizeof *t, t, 0))
        print(info, L"  Platform: %s\r\n", t);
    GetSystemInfo(&s);
    print(info, L"  Processor: type %u, architecture %u, level %u, revision %u\r\n", (unsigned)s.dwProcessorType,
          (unsigned)s.wProcessorArchitecture, (unsigned)s.wProcessorLevel, (unsigned)s.wProcessorRevision);

    d = GetDC(NULL);
    print(info, L"\r\n[Display]\r\n  %d x %d, %d bits per pixel\r\n", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
          GetDeviceCaps(d, BITSPIXEL));
    ReleaseDC(NULL, d);

    m.dwLength = sizeof m;
    GlobalMemoryStatus(&m);
    print(info, L"\r\n[Memory]\r\n  %u KB, %u KB free\r\n", (unsigned)(m.dwTotalPhys >> 10), (unsigned)(m.dwAvailPhys >> 10));

    print(info, L"\r\n[Disks]\r\n");
    for (unsigned i = 0; i < sizeof DISKS / sizeof *DISKS; i++) {
        ULARGE_INTEGER available, total, unused;

        if (GetDiskFreeSpaceExW(DISKS[i], &available, &total, &unused))
            print(info, L"  %s: %u MB, %u MB free\r\n", DISKS[i], (unsigned)(total.QuadPart >> 20), (unsigned)(available.QuadPart >> 20));
        else
            print(info, L"  %s: not present\r\n", DISKS[i]);
    }

    print(info, L"\r\n[Windows]\r\n");
    EnumWindows(list_window, 0);
    list_processes();
    CloseHandle(info);
}

/* ---- tree.txt ---- */

static bool is_dots(const WCHAR *name)
{
    return !lstrcmpW(name, L".") || !lstrcmpW(name, L"..");
}

static HANDLE find_first(WCHAR *path, WIN32_FIND_DATAW *a)
{
    int n = extend(path, L"*");
    HANDLE h;

    if (n < 0)
        return INVALID_HANDLE_VALUE;
    h = FindFirstFileW(path, a);
    path[n] = 0;
    return h;
}

static void list_folder(HANDLE f, int depth)
{
    WIN32_FIND_DATAW a;
    HANDLE h = find_first(from, &a);

    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        bool is_folder = a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY;
        int n;

        if (is_dots(a.cFileName) || (n = extend(from, a.cFileName)) < 0)
            continue;
        if (++lines <= TREE_LIMIT) {
            print(f, L"%s%s\t%u\t%04X\r\n", from, is_folder ? L"\\" : L"", (unsigned)a.nFileSizeLow, (unsigned)a.dwFileAttributes);
            /* cards and USB drives appear in the root as temporary folders: they are listed, not entered */
            if (is_folder && depth < MAX_DEPTH && (depth || !(a.dwFileAttributes & FILE_ATTRIBUTE_TEMPORARY)))
                list_folder(f, depth + 1);
        }
        from[n] = 0;
    } while (lines <= TREE_LIMIT && FindNextFileW(h, &a));
    FindClose(h);
}

static void collect_tree(void)
{
    HANDLE f = create(L"tree.txt");

    lstrcpyW(from, L"\\");
    list_folder(f, 0);
    CloseHandle(f);
}

/* ---- registry.txt ---- */

static void print_value(HANDLE f, DWORD type, const BYTE *b, DWORD n)
{
    const WCHAR *s = (const WCHAR *)b;
    WCHAR t[PATH_SIZE];

    if (type == REG_DWORD && n >= 4) {
        print(f, L"dword:%08X", (unsigned)*(const DWORD *)b);
    } else if (type == REG_SZ || type == REG_EXPAND_SZ) {
        cut(t, s, n / 2 + 1 < PATH_SIZE ? (int)(n / 2 + 1) : PATH_SIZE);
        print(f, L"\"%s\"", t);
    } else if (type == REG_MULTI_SZ) {
        write_text(f, L"multi:");
        for (DWORD i = 0, left = n / 2; left && s[i]; ) {
            cut(t, s + i, left + 1 < PATH_SIZE ? (int)(left + 1) : PATH_SIZE);
            print(f, L"\"%s\" ", t);
            while (left && s[i])
                i++, left--;
            if (left)
                i++, left--;
        }
    } else {
        print(f, L"hex(%u):", (unsigned)type);
        for (DWORD i = 0; i < n && i < 256; i++)
            print(f, L"%02X", b[i]);
        if (n > 256)
            print(f, L"... (%u bytes)", (unsigned)n);
    }
}

static void list_key(HANDLE f, HKEY root, const WCHAR *root_name, int depth)
{
    static BYTE data[4096] __attribute__((aligned(4)));
    static WCHAR value[260];
    WCHAR name[260];
    HKEY k = root;

    if (key_path[0] && RegOpenKeyExW(root, key_path, 0, 0, &k) != ERROR_SUCCESS)
        return;
    print(f, L"\r\n[%s\\%s]\r\n", root_name, key_path);
    for (DWORD i = 0; i < 2000; i++) {
        DWORD room = 260, type, n = sizeof data;
        LONG e = RegEnumValueW(k, i, value, &room, NULL, &type, data, &n);

        if (e == ERROR_MORE_DATA) {
            print(f, L"  (value %u is too large)\r\n", (unsigned)i);
            continue;
        }
        if (e != ERROR_SUCCESS)
            break;
        print(f, L"  \"%s\"=", value[0] ? value : L"@");
        print_value(f, type, data, n);
        write_text(f, L"\r\n");
    }
    for (DWORD i = 0; depth < MAX_DEPTH; i++) {
        DWORD room = 260;
        int n;

        if (RegEnumKeyExW(k, i, name, &room, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            break;
        n = extend(key_path, name);
        if (n < 0)
            continue;
        list_key(f, root, root_name, depth + 1);
        key_path[n] = 0;
    }
    if (k != root)
        RegCloseKey(k);
}

static void collect_registry(void)
{
    HANDLE f = create(L"registry.txt");

    key_path[0] = 0;
    list_key(f, HKEY_LOCAL_MACHINE, L"HKLM", 0);
    list_key(f, HKEY_CURRENT_USER, L"HKCU", 0);
    CloseHandle(f);
}

/* ---- file copy ---- */

static void copy_folder(int depth)
{
    WIN32_FIND_DATAW a;
    HANDLE h;

    CreateDirectoryW(to, NULL);
    h = find_first(from, &a);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();

        if (e != ERROR_NO_MORE_FILES)    /* empty folder */
            print(errors, L"not opened (code %u): %s\r\n", (unsigned)e, from);
        return;
    }
    do {
        int n, m;

        if (is_dots(a.cFileName))
            continue;
        n = extend(from, a.cFileName);
        m = extend(to, a.cFileName);
        if (n < 0 || m < 0 || depth > MAX_DEPTH) {
            print(errors, L"skipped, path too long: %s\r\n", from);
        } else if (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            copy_folder(depth + 1);
        } else if (a.nFileSizeHigh || a.nFileSizeLow > FILE_LIMIT) {
            print(errors, L"skipped, file too large: %s\r\n", from);
        } else if (total_bytes + a.nFileSizeLow > TOTAL_LIMIT) {
            print(errors, L"skipped, total limit reached: %s\r\n", from);
        } else {
            say(1, L"%s", from);
            if (CopyFileW(from, to, FALSE)) {
                copied++;
                total_bytes += a.nFileSizeLow;
            } else {
                DWORD e = GetLastError();

                failed++;
                print(errors, L"not copied (code %u): %s\r\n", (unsigned)e, from);
            }
        }
        if (n >= 0)
            from[n] = 0;
        if (m >= 0)
            to[m] = 0;
    } while (FindNextFileW(h, &a));
    FindClose(h);
}

static void copy_tree(const WCHAR *source)
{
    if (GetFileAttributesW(source) == 0xFFFFFFFF) {
        print(errors, L"not present: %s\r\n", source);
        return;
    }
    say(0, L"Copying %s", source);
    lstrcpyW(from, source);
    wsprintfW(to, L"%s%s", folder, source);
    copy_folder(0);
}

/* ---- startup ---- */

static bool prepare(HINSTANCE program)
{
    static const WCHAR CARD[] = L"\\Storage Card\\";
    WCHAR start[sizeof CARD / sizeof *CARD], done[PATH_SIZE], *p;
    WNDCLASSW c;

    CreateMutexW(NULL, FALSE, L"FileCollector");
    if (GetLastError() == ERROR_ALREADY_EXISTS)
        return false;
    GetModuleFileNameW(NULL, folder, PATH_SIZE);
    for (p = folder + lstrlenW(folder); p > folder && *p != L'\\';)
        p--;
    *p = 0;
    cut(start, folder, sizeof CARD / sizeof *CARD);
    if (lstrcmpiW(start, CARD))    /* never write outside the card */
        return false;
    wsprintfW(done, L"%s\\done.txt", folder);
    if (GetFileAttributesW(done) != 0xFFFFFFFF)
        return false;
    ZeroMemory(&c, sizeof c);
    c.lpfnWndProc = handle;
    c.hInstance = program;
    c.lpszClassName = L"FileCollector";
    RegisterClassW(&c);
    window = CreateWindowExW(WS_EX_TOPMOST, c.lpszClassName, L"File collector", WS_POPUP | WS_VISIBLE, 0, 0,
                             GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), NULL, NULL, program, NULL);
    SetForegroundWindow(window);
    return window != NULL;
}

int WINAPI WinMain(HINSTANCE program, HINSTANCE previous, LPWSTR command, int show_mode)
{
    DWORD started = GetTickCount();
    HANDLE f;
    MSG m;

    (void)previous; (void)command; (void)show_mode;
    if (!prepare(program))
        return 0;
    say(2, L"Do not turn off the ignition until \"Finished\" appears.");
    for (DWORD t = GetTickCount(); GetTickCount() - t < SETTLE_MS; Sleep(500))
        say(0, L"Waiting for the head unit to finish starting");
    errors = create(L"errors.txt");
    say(0, L"Reading system information");
    collect_info();
    say(0, L"Listing files");
    collect_tree();
    say(0, L"Reading the registry");
    collect_registry();
    copy_tree(L"\\StaticStore");
    copy_tree(L"\\NAND FLASH");
    copy_tree(L"\\Windows");
    print(errors, L"%u files copied, %u MB, %u failed, %u s\r\n", (unsigned)copied, (unsigned)(total_bytes >> 20), (unsigned)failed,
          (unsigned)((GetTickCount() - started) / 1000));
    CloseHandle(errors);
    f = create(L"done.txt");
    write_text(f, L"Delete this file to run the collector again.\r\n");
    CloseHandle(f);
    say(0, L"Finished");
    say(1, L"%u files copied (%u MB), %u failed. See errors.txt on the card.", (unsigned)copied, (unsigned)(total_bytes >> 20),
        (unsigned)failed);
    say(2, L"The ignition can be turned off.");
    while (GetMessageW(&m, NULL, 0, 0) > 0)
        DispatchMessageW(&m);
    return 0;
}
