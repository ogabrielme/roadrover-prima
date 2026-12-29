#include "i2c.h"

/* Same values as Manager.exe: 0019ed74, 0019eed8, 0019f3d4, 0019f0b8 and 0019f2c8 */
#define TRANSFER    0x220004
#define SHORT_CLOCK 100000
#define LONG_CLOCK  200000

typedef struct {
    DWORD write_address, read_address;    /* with the direction bit */
    const uint8_t *read_sequence;         /* the bus signals of each step, as expected by the driver */
    DWORD read_length;
    const uint8_t *write_sequence;
    DWORD write_length;
    DWORD reserved[4];
    DWORD clock;
    DWORD reg;                            /* the least significant byte is sent first */
    DWORD is_read;
    const uint8_t *data;
    DWORD count;
} request_t;

typedef char request_must_have_60_bytes[sizeof(request_t) == 60 ? 1 : -1];

HANDLE i2c_open(const WCHAR *name)
{
    return CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
}

static bool transfer(HANDLE bus, uint8_t chip, DWORD reg, bool is_read, const uint8_t *data, int n, const uint8_t *sequence,
                     DWORD length, DWORD clock)
{
    request_t r = { (DWORD)chip << 1, (DWORD)chip << 1 | 1, is_read ? sequence : NULL, is_read ? length : 0,
                    is_read ? NULL : sequence, is_read ? 0 : length, { 0, 0, 0, 0 }, clock, reg, is_read, data, (DWORD)n };
    DWORD done = 0;

    return DeviceIoControl(bus, TRANSFER, NULL, 0, &r, sizeof r, &done, NULL) != 0;
}

static DWORD reverse_bytes(uint32_t reg)
{
    return (reg >> 16 & 0xFF) | (reg & 0xFF00) | (reg & 0xFF) << 16;
}

bool i2c_write(HANDLE bus, uint8_t chip, uint8_t reg, uint8_t value)
{
    static const uint8_t SEQUENCE[] = { 0xA1, 0x23, 0x64 };
    return transfer(bus, chip, reg, false, &value, 1, SEQUENCE, sizeof SEQUENCE, SHORT_CLOCK);
}

bool i2c_read(HANDLE bus, uint8_t chip, uint8_t reg, uint8_t *value)
{
    static const uint8_t SEQUENCE[] = { 0xA1, 0x63, 0xA2, 0x54 };
    return transfer(bus, chip, reg, true, value, 1, SEQUENCE, sizeof SEQUENCE, SHORT_CLOCK);
}

bool i2c_write_long(HANDLE bus, uint8_t chip, uint32_t reg, const uint8_t *data, int n)
{
    static const uint8_t SEQUENCE[] = { 0xA1, 0x23, 0x23, 0x23, 0x64 };
    return transfer(bus, chip, reverse_bytes(reg), false, data, n, SEQUENCE, sizeof SEQUENCE, LONG_CLOCK);
}

bool i2c_read_long(HANDLE bus, uint8_t chip, uint32_t reg, uint8_t *data, int n)
{
    static const uint8_t SEQUENCE[] = { 0xA1, 0x23, 0x23, 0x23, 0xA2, 0x54 };
    return transfer(bus, chip, reverse_bytes(reg), true, data, n, SEQUENCE, sizeof SEQUENCE, LONG_CLOCK);
}
