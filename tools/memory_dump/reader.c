/* reader.dll: gives dump.exe read access to the NAND flash areas that Windows does not expose.
   It is loaded as a stream driver, runs in the device manager and imports no functions. It has no write operation. */
#include "reader.h"

typedef unsigned long DWORD;
typedef unsigned char BYTE;
typedef int (*read_sector_t)(DWORD sector, BYTE *data, BYTE *spare, DWORD count);

#define EXPORTED __declspec(dllexport)

static BYTE buffer[MAX_SECTOR + TRAILER];

int DllEntry(void *self, DWORD reason, void *unused)
{
    (void)self; (void)reason; (void)unused;
    return 1;
}

static void copy(BYTE *to, const volatile BYTE *from, DWORD n)
{
    while (n--)
        *to++ = *from++;
}

static void read_sector(DWORD sector, DWORD bytes)
{
    volatile BYTE *b = buffer;

    for (DWORD i = 0; i < bytes + SPARE; i++)    /* Clears the previous sector, in case the read fails halfway. */
        b[i] = 0xFF;
    b[bytes + SPARE] = ((read_sector_t)DRIVER_READ)(sector, buffer, buffer + bytes, 1) != 0;
}

EXPORTED DWORD RDR_Init(DWORD key) { (void)key; return 1; }
EXPORTED int RDR_Deinit(DWORD d) { (void)d; return 1; }
EXPORTED DWORD RDR_Open(DWORD d, DWORD how, DWORD share) { (void)d; (void)how; (void)share; return 1; }
EXPORTED int RDR_Close(DWORD d) { (void)d; return 1; }

EXPORTED int RDR_IOControl(DWORD d, DWORD request, const DWORD *in, DWORD in_n, BYTE *out, DWORD out_n, DWORD *done)
{
    (void)d;
    if (!in || in_n != sizeof *in || !out)
        return 0;
    if (request == READ_MEMORY) {
        copy(out, (const BYTE *)*in, out_n);
    } else if (request == READ_SECTOR && out_n > TRAILER && out_n <= sizeof buffer) {
        read_sector(*in, out_n - TRAILER);
        copy(out, buffer, out_n);
    } else {
        return 0;
    }
    if (done)
        *done = out_n;
    return 1;
}
