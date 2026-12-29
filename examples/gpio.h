/* Processor GPIO, through the RDO1: driver. The known pins are listed in docs/hardware.md. */
#ifndef GPIO_H
#define GPIO_H

#include <windows.h>
#include <stdbool.h>

/* Returns INVALID_HANDLE_VALUE on failure. */
HANDLE gpio_open(void);

bool gpio_set(HANDLE gpio, int group, int pin, int level);
bool gpio_release(HANDLE gpio, int group, int pin);    /* configures the pin as an input */

#endif
