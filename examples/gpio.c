#include "gpio.h"

/* Same values as Manager.exe: 0019e838 and 0019e89c */
#define PIN_CONTROL 0x220404

typedef struct { DWORD group, pin, output, level; } request_t;

HANDLE gpio_open(void)
{
    return CreateFileW(L"RDO1:", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
}

bool gpio_set(HANDLE gpio, int group, int pin, int level)
{
    request_t r = { (DWORD)group, (DWORD)pin, 1, (DWORD)level };

    return DeviceIoControl(gpio, PIN_CONTROL, &r, sizeof r, NULL, 0, NULL, NULL) != 0;
}

bool gpio_release(HANDLE gpio, int group, int pin)
{
    request_t r = { (DWORD)group, (DWORD)pin, 0, 0 };
    DWORD level = 1;

    return DeviceIoControl(gpio, PIN_CONTROL, &r, sizeof r, &level, 0, NULL, NULL) != 0;
}
