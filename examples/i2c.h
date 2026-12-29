/* I2C buses of the head unit. See docs/hardware.md and, for the registers of each chip, docs/audio.md and docs/video.md.

   A write to the wrong bus or chip also returns success. The functions are not thread-safe: calls from more than one thread need
   a lock. chip is the 7-bit address. */
#ifndef I2C_H
#define I2C_H

#include <windows.h>
#include <stdbool.h>
#include <stdint.h>

/* name: L"I2C1:" or L"I2C2:". Returns INVALID_HANDLE_VALUE on failure. */
HANDLE i2c_open(const WCHAR *name);

/* 8-bit register and value: every chip except the SAF7741 */
bool i2c_write(HANDLE bus, uint8_t chip, uint8_t reg, uint8_t value);
bool i2c_read(HANDLE bus, uint8_t chip, uint8_t reg, uint8_t *value);

/* 24-bit register and n bytes: SAF7741 */
bool i2c_write_long(HANDLE bus, uint8_t chip, uint32_t reg, const uint8_t *data, int n);
bool i2c_read_long(HANDLE bus, uint8_t chip, uint32_t reg, uint8_t *data, int n);

#endif
