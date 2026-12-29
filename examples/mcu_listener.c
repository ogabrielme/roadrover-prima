/* listener.exe: shows the packets sent by the MCU and records them in \Storage Card\Listener\mcu.txt.
   It never writes to the serial port. Manager.exe must be closed first, since it opens the port for exclusive access:
   RR_AUTORUN.mscr does it. */
#include <windows.h>
#include <stdarg.h>
#include "mcu.h"

#define BAUD_RATE 38400
#define LINES     14
#define COLUMNS   80
#define RECORDING L"\\Storage Card\\Listener\\mcu.txt"

static WCHAR screen[LINES][COLUMNS];
static HWND window;
static HANDLE recording = INVALID_HANDLE_VALUE;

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
        for (int i = 0; i < LINES; i++) {
            RECT line = { 20, 20 + i * 32, r.right - 20, 52 + i * 32 };
            DrawTextW(d, screen[i], -1, &line, DT_SINGLELINE | DT_NOPREFIX);
        }
        EndPaint(w, &p);
        return 0;
    }
    if (m == WM_ERASEBKGND)
        return 1;
    return DefWindowProcW(w, m, a, b);
}

static void show(const WCHAR *how, ...)
{
    WCHAR s[1100];
    va_list v;
    DWORD n;

    va_start(v, how);
    wvsprintfW(s, how, v);
    va_end(v);
    if (recording != INVALID_HANDLE_VALUE) {
        WriteFile(recording, s, lstrlenW(s) * sizeof *s, &n, NULL);
        WriteFile(recording, L"\r\n", 4, &n, NULL);
        FlushFileBuffers(recording);    /* the power is cut without notice */
    }
    MoveMemory(screen[0], screen[1], sizeof screen - sizeof screen[0]);
    for (n = 0; n < COLUMNS - 1 && s[n]; n++)
        screen[LINES - 1][n] = s[n];
    screen[LINES - 1][n] = 0;
    InvalidateRect(window, NULL, FALSE);
}

static void show_packet(DWORD time, const mcu_packet_t *p)
{
    WCHAR data[3 * MCU_MAX_DATA + 1] = L"";

    for (int i = 0; i < p->size; i++)
        wsprintfW(data + 3 * i, L" %02X", p->data[i]);
    show(L"%u.%03u  %02X:%s", (unsigned)(time / 1000), (unsigned)(time % 1000), p->command, data);
}

/* Returns 0, or the Windows error. */
static DWORD open_port(HANDLE *port)
{
    COMMTIMEOUTS timeouts = { MAXDWORD, 0, 0, 0, 0 };    /* ReadFile returns at once with what has arrived */
    DCB dcb;

    /* the same access as Manager.exe, although nothing is written */
    *port = CreateFileW(L"COM2:", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (*port == INVALID_HANDLE_VALUE)
        return GetLastError();
    ZeroMemory(&dcb, sizeof dcb);
    dcb.DCBlength = sizeof dcb;
    if (!GetCommState(*port, &dcb))
        return GetLastError();
    dcb.BaudRate = BAUD_RATE;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fDtrControl = DTR_CONTROL_DISABLE;
    return SetCommState(*port, &dcb) && SetCommTimeouts(*port, &timeouts) ? 0 : GetLastError();
}

int WINAPI WinMain(HINSTANCE program, HINSTANCE previous, LPWSTR command, int show_mode)
{
    static mcu_reader_t reader;
    WNDCLASSW c;
    HANDLE port;
    DWORD n, error;
    MSG m;

    (void)previous; (void)command; (void)show_mode;
    CreateMutexW(NULL, FALSE, L"McuListener");
    if (GetLastError() == ERROR_ALREADY_EXISTS)
        return 0;
    ZeroMemory(&c, sizeof c);
    c.lpfnWndProc = handle;
    c.hInstance = program;
    c.lpszClassName = L"McuListener";
    RegisterClassW(&c);
    window = CreateWindowExW(WS_EX_TOPMOST, c.lpszClassName, L"MCU listener", WS_POPUP | WS_VISIBLE, 0, 0,
                             GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), NULL, NULL, program, NULL);
    recording = CreateFileW(RECORDING, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (recording != INVALID_HANDLE_VALUE)
        WriteFile(recording, L"\xFEFF", 2, &n, NULL);

    error = open_port(&port);
    if (error)
        show(L"COM2: did not open, error %u. Is Manager.exe still running?", (unsigned)error);
    else
        show(L"Listening. Press the steering wheel buttons or engage the reverse gear.");
    for (;;) {
        uint8_t b[256];

        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE))
            DispatchMessageW(&m);
        n = 0;
        if (error || !ReadFile(port, b, sizeof b, &n, NULL) || !n) {
            Sleep(10);
            continue;
        }
        for (DWORD i = 0; i < n; i++)
            if (mcu_read_byte(&reader, b[i]) == MCU_PACKET)
                show_packet(GetTickCount(), &reader.packet);
    }
}
