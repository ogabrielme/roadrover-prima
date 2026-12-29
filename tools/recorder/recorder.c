/* recorder.dll: records the traffic between Manager.exe and the device drivers.

   A patched copy of Manager.exe (see patch_imports.py) imports these functions instead of the ones in coredll.dll. Each function
   calls the original one, records the parameters and the data, and returns the same result and the same last error. Records are
   written to the SD card only. */
#include <windows.h>
#include <string.h>

/* Not declared in the CeGCC headers. */
BOOL WINAPI KernelIoControl(DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD);
DWORD WINAPI GetEventData(HANDLE);
int __cdecl _vsnwprintf_s(WCHAR *, size_t, size_t, const WCHAR *, void *);

#define BUFFER_SIZE  (512 * 1024)
#define MAX_HANDLES  128

enum { OPEN = 1, CLOSE, READ, WRITE, IOCTL, TEXT_LINE, EVENT, CREATE_EVENT, PROCESS, SHELL, LIBRARY, REG_OPEN,
       REG_WRITE, REG_READ, MESSAGE, SERIAL, FILE_WRITE, WAVE, START, LOST, KIOCTL };

#pragma pack(push, 1)
typedef struct { WORD mark; BYTE type, spare; DWORD time, a, b, c, size; } header_t;
#pragma pack(pop)

typedef struct { const void *p; DWORD n; } part_t;

static CRITICAL_SECTION lock;
static BYTE buffer[2][BUFFER_SIZE];
static DWORD filled[2];
static int current;
static DWORD lost;
static HANDLE thread;
static struct { HANDLE h; int kind; } handles[MAX_HANDLES];

static DWORD WINAPI writer_thread(LPVOID unused)
{
    WCHAR name[80];
    SYSTEMTIME t;
    HANDLE f;

    (void)unused;
    GetLocalTime(&t);
    wsprintfW(name, L"\\Storage Card\\Recorder\\rec_%02d%02d%02d.bin", t.wHour, t.wMinute, t.wSecond);
    f = CreateFileW(name, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return 1;
    for (;;) {
        int index;
        DWORD n, done = 0;

        Sleep(500);
        EnterCriticalSection(&lock);
        index = current;
        n = filled[index];
        if (n) {
            current = !index;
            filled[current] = 0;
        }
        LeaveCriticalSection(&lock);
        if (!n)
            continue;
        if (!WriteFile(f, buffer[index], n, &done, NULL) || done != n)
            return 2;
        FlushFileBuffers(f);
    }
}

static void put(BYTE **p, const void *from, DWORD n)
{
    if (n)
        memcpy(*p, from, n);
    *p += n;
}

static void record(BYTE type, DWORD a, DWORD b, DWORD c, const part_t *parts, int count)
{
    header_t k = { 0xA55A, type, 0, GetTickCount(), a, b, c, 0 };
    int i;

    for (i = 0; i < count; i++)
        k.size += parts[i].n;
    EnterCriticalSection(&lock);
    if (!thread)
        thread = CreateThread(NULL, 0, writer_thread, NULL, 0, NULL);
    if (filled[current] + 2 * sizeof k + k.size > BUFFER_SIZE) {
        lost++;
    } else {
        BYTE *p = buffer[current] + filled[current];
        if (lost) {
            header_t q = { 0xA55A, LOST, 0, k.time, lost, 0, 0, 0 };
            put(&p, &q, sizeof q);
            lost = 0;
        }
        put(&p, &k, sizeof k);
        for (i = 0; i < count; i++)
            put(&p, parts[i].p, parts[i].n);
        filled[current] = (DWORD)(p - buffer[current]);
    }
    LeaveCriticalSection(&lock);
}

static part_t text(const WCHAR *s, DWORD limit)
{
    part_t r = { s, 0 };
    if (s && !IsBadReadPtr(s, 2))
        while (r.n / 2 < limit && s[r.n / 2])
            r.n += 2;
    return r;
}

static part_t bytes(const void *p, DWORD n, DWORD limit)
{
    part_t r = { p, n < limit ? n : limit };
    if (!p || !r.n || IsBadReadPtr(p, r.n))
        r.n = 0;
    return r;
}

static const part_t TEXT_END = { L"\0", 2 };

/* 0: unknown handle; 1: regular file; 2: device, such as COM0: */
static int kind_of(HANDLE h)
{
    int i, r = 0;
    EnterCriticalSection(&lock);
    for (i = 0; i < MAX_HANDLES; i++)
        if (handles[i].kind && handles[i].h == h)
            r = handles[i].kind;
    LeaveCriticalSection(&lock);
    return r;
}

HANDLE WINAPI g_CreateFileW(LPCWSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES s, DWORD how, DWORD attr,
                            HANDLE template)
{
    HANDLE h = CreateFileW(name, access, share, s, how, attr, template);
    DWORD e = GetLastError();
    part_t p = text(name, 260);
    const WCHAR *w = name;
    int i, kind = p.n >= 4 && (w[p.n / 2 - 1] == ':' || (w[0] == '\\' && w[1] == '$')) ? 2 : 1;

    if (h != INVALID_HANDLE_VALUE) {
        EnterCriticalSection(&lock);
        for (i = 0; i < MAX_HANDLES; i++)
            if (!handles[i].kind || handles[i].h == h) {
                handles[i].h = h;
                handles[i].kind = kind;
                break;
            }
        LeaveCriticalSection(&lock);
    }
    record(OPEN, (DWORD)h, access, h == INVALID_HANDLE_VALUE ? e : 0, &p, 1);
    SetLastError(e);
    return h;
}

BOOL WINAPI g_CloseHandle(HANDLE h)
{
    int i, kind = 0;
    BOOL r;
    DWORD e;

    /* Before closing: afterwards, CreateFile may reuse the same handle value. */
    EnterCriticalSection(&lock);
    for (i = 0; i < MAX_HANDLES; i++)
        if (handles[i].kind && handles[i].h == h) {
            kind = handles[i].kind;
            handles[i].kind = 0;
        }
    LeaveCriticalSection(&lock);
    if (kind)
        record(CLOSE, (DWORD)h, 0, 0, NULL, 0);
    r = CloseHandle(h);
    e = GetLastError();
    SetLastError(e);
    return r;
}

BOOL WINAPI g_ReadFile(HANDLE h, LPVOID to, DWORD n, LPDWORD done, LPOVERLAPPED o)
{
    BOOL r = ReadFile(h, to, n, done, o);
    DWORD e = GetLastError();

    if (done && *done && kind_of(h) == 2) {
        part_t p = bytes(to, *done, 4096);
        record(READ, (DWORD)h, *done, (DWORD)r, &p, 1);
    }
    SetLastError(e);
    return r;
}

BOOL WINAPI g_WriteFile(HANDLE h, LPCVOID from, DWORD n, LPDWORD done, LPOVERLAPPED o)
{
    int q = kind_of(h);
    BOOL r;
    DWORD e;

    /* Recorded before the call, so that a reply never precedes its request. */
    if (q) {
        part_t p = bytes(from, n, 4096);
        record(q == 2 ? WRITE : FILE_WRITE, (DWORD)h, n, 0, &p, 1);
    }
    r = WriteFile(h, from, n, done, o);
    e = GetLastError();
    SetLastError(e);
    return r;
}

BOOL WINAPI g_DeviceIoControl(HANDLE h, DWORD code, LPVOID in, DWORD nin, LPVOID out, DWORD nout, LPDWORD done,
                              LPOVERLAPPED o)
{
    BYTE before[64];
    DWORD start = GetTickCount(), e, *i2c = NULL, m[4];
    part_t p[5] = { { m, sizeof m }, bytes(in, nin, 64), bytes(out, nout, 64), { NULL, 0 }, { NULL, 0 } };
    BOOL r;

    if (p[2].n)
        memcpy(before, out, p[2].n);
    r = DeviceIoControl(h, code, in, nin, out, nout, done, o);
    e = GetLastError();
    /* I2C transfer: the structure holds a pointer to the data, valid at this point for both reads and writes. */
    if (code == 0x220004 && p[2].n == 60) {
        i2c = (DWORD *)before;
        p[3] = bytes((const void *)i2c[13], i2c[14], 1024);
    } else if (p[2].n) {
        p[3] = bytes(out, nout, 64);
    }
    p[2].p = before;
    m[0] = p[1].n;
    m[1] = p[2].n;
    m[2] = p[3].n;
    m[3] = GetTickCount() - start;
    record(IOCTL, (DWORD)h, code, (DWORD)r, p, 4);
    SetLastError(e);
    return r;
}

BOOL WINAPI g_KernelIoControl(DWORD code, LPVOID in, DWORD nin, LPVOID out, DWORD nout, LPDWORD done)
{
    BOOL r = KernelIoControl(code, in, nin, out, nout, done);
    DWORD e = GetLastError(), m[2];
    part_t p[3] = { { m, sizeof m }, bytes(in, nin, 64), bytes(out, nout, 128) };

    m[0] = p[1].n;
    m[1] = p[2].n;
    record(KIOCTL, 0, code, (DWORD)r, p, 3);
    SetLastError(e);
    return r;
}

/* Manager.exe uses this function only to format the lines of its debug log. */
int __cdecl g_vsnwprintf_s(WCHAR *to, size_t room, size_t limit, const WCHAR *format, void *list)
{
    int r = _vsnwprintf_s(to, room, limit, format, list);
    DWORD e = GetLastError();

    if (r > 0) {
        part_t p = text(to, 2000);
        record(TEXT_LINE, 0, 0, 0, &p, 1);
    }
    SetLastError(e);
    return r;
}

DWORD WINAPI g_GetEventData(HANDLE h)
{
    DWORD r = GetEventData(h), e = GetLastError();
    record(EVENT, (DWORD)h, r, 0, NULL, 0);
    SetLastError(e);
    return r;
}

HANDLE WINAPI g_CreateEventW(LPSECURITY_ATTRIBUTES s, BOOL manual, BOOL signaled, LPWSTR name)
{
    HANDLE h = CreateEventW(s, manual, signaled, name);
    DWORD e = GetLastError();

    if (name) {
        part_t p = text(name, 260);
        record(CREATE_EVENT, (DWORD)h, e, 0, &p, 1);
    }
    SetLastError(e);
    return h;
}

BOOL WINAPI g_CreateProcessW(LPCWSTR name, LPCWSTR command, LPSECURITY_ATTRIBUTES a, LPSECURITY_ATTRIBUTES b, BOOL c,
                             DWORD d, LPVOID f, LPWSTR g, LPSTARTUPINFOW h, LPPROCESS_INFORMATION i)
{
    BOOL r = CreateProcessW(name, (LPWSTR)command, a, b, c, d, f, g, h, i);
    DWORD e = GetLastError();
    part_t p[3] = { text(name, 260), TEXT_END, text(command, 1000) };

    record(PROCESS, (DWORD)r, e, 0, p, 3);
    SetLastError(e);
    return r;
}

BOOL WINAPI g_ShellExecuteEx(LPSHELLEXECUTEINFOW s)
{
    BOOL r = ShellExecuteEx(s);
    DWORD e = GetLastError();
    part_t p[3] = { text(s ? s->lpFile : NULL, 260), TEXT_END, text(s ? s->lpParameters : NULL, 1000) };

    record(SHELL, (DWORD)r, e, 0, p, 3);
    SetLastError(e);
    return r;
}

HINSTANCE WINAPI g_LoadLibraryW(LPCWSTR name)
{
    HINSTANCE h = LoadLibraryW(name);
    DWORD e = GetLastError();
    part_t p = text(name, 260);

    record(LIBRARY, (DWORD)h, e, 0, &p, 1);
    SetLastError(e);
    return h;
}

LONG WINAPI g_RegOpenKeyExW(HKEY k, LPCWSTR name, DWORD x, REGSAM y, PHKEY opened_key)
{
    LONG r = RegOpenKeyExW(k, name, x, y, opened_key);
    part_t p = text(name, 260);

    record(REG_OPEN, (DWORD)k, r == 0 && opened_key ? (DWORD)*opened_key : 0, (DWORD)r, &p, 1);
    return r;
}

LONG WINAPI g_RegCreateKeyExW(HKEY k, LPCWSTR name, DWORD x, LPWSTR class_name, DWORD op, REGSAM y, LPSECURITY_ATTRIBUTES s,
                              PHKEY opened_key, LPDWORD disp)
{
    LONG r = RegCreateKeyExW(k, name, x, class_name, op, y, s, opened_key, disp);
    part_t p = text(name, 260);

    record(REG_OPEN, (DWORD)k, r == 0 && opened_key ? (DWORD)*opened_key : 0, (DWORD)r, &p, 1);
    return r;
}

LONG WINAPI g_RegSetValueExW(HKEY k, LPCWSTR name, DWORD x, DWORD type, const BYTE *d, DWORD n)
{
    LONG r = RegSetValueExW(k, name, x, type, d, n);
    part_t p[3] = { text(name, 260), TEXT_END, bytes(d, n, 1024) };

    record(REG_WRITE, (DWORD)k, type, (DWORD)r, p, 3);
    return r;
}

LONG WINAPI g_RegQueryValueExW(HKEY k, LPCWSTR name, LPDWORD x, LPDWORD type, LPBYTE d, LPDWORD n)
{
    LONG r = RegQueryValueExW(k, name, x, type, d, n);
    part_t p[3] = { text(name, 260), TEXT_END, bytes(r == 0 ? d : NULL, r == 0 && n ? *n : 0, 1024) };

    record(REG_READ, (DWORD)k, r == 0 && type ? *type : 0, (DWORD)r, p, 3);
    return r;
}

LONG WINAPI g_DispatchMessageW(const MSG *m)
{
    /* Touch, key, command and application messages. Paint and timer messages are left out. */
    if (m && ((m->message >= WM_KEYDOWN && m->message <= WM_SYSDEADCHAR) || m->message == WM_COMMAND ||
              (m->message >= WM_LBUTTONDOWN && m->message <= WM_LBUTTONDBLCLK) || m->message >= WM_USER)) {
        part_t p = { &m->hwnd, sizeof m->hwnd };
        record(MESSAGE, m->message, (DWORD)m->wParam, (DWORD)m->lParam, &p, 1);
    }
    return DispatchMessageW(m);
}

BOOL WINAPI g_SetCommState(HANDLE h, LPDCB d)
{
    BOOL r = SetCommState(h, d);
    DWORD e = GetLastError();
    part_t p = bytes(d, sizeof *d, sizeof *d);

    record(SERIAL, (DWORD)h, 1, (DWORD)r, &p, 1);
    SetLastError(e);
    return r;
}

BOOL WINAPI g_SetCommTimeouts(HANDLE h, LPCOMMTIMEOUTS t)
{
    BOOL r = SetCommTimeouts(h, t);
    DWORD e = GetLastError();
    part_t p = bytes(t, sizeof *t, sizeof *t);

    record(SERIAL, (DWORD)h, 2, (DWORD)r, &p, 1);
    SetLastError(e);
    return r;
}

BOOL WINAPI DllMain(HANDLE self, DWORD reason, LPVOID unused)
{
    (void)self;
    (void)unused;
    if (reason == DLL_PROCESS_ATTACH) {
        SYSTEMTIME t;
        part_t p = { &t, sizeof t };
        InitializeCriticalSection(&lock);
        GetLocalTime(&t);
        /* The writer thread is created by the first record after the process has started, not inside DllMain. */
        filled[0] = 0;
        thread = (HANDLE)1;
        record(START, 1, 0, 0, &p, 1);
        thread = NULL;
    }
    return TRUE;
}
