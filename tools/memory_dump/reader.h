/* Interface between dump.exe and reader.dll, which runs inside the Windows CE device manager. */
#ifndef READER_H
#define READER_H

#define READ_MEMORY    0x222004        /* in: virtual address; out: memory contents */
#define READ_SECTOR    0x222008        /* in: sector number; out: data, 8 spare bytes and a status byte (1: read, 0: failed) */

/* NAND flash driver. Its code is identical in system versions V1.68, V1.73, V1.74, V1.76 and V1.80, except for three timestamps.
   dump.c verifies the checksum before the first call to DRIVER_READ. */
#define DRIVER         0xC0291000u
#define DRIVER_SIZE    0x127B4u        /* up to the end of the code: the rest of the page is not initialized */
#define DRIVER_CRC     0x2FC795A3u     /* CRC-32 with the three timestamps zeroed */
#define DRIVER_READ    0xC029DA94u     /* FMD_ReadSector(sector, data, spare, count): read only, takes the driver lock */
#define FLASH_INFO     0xC02A4518u     /* type, blocks, bytes per block, sectors per block, bytes per sector */
#define FLASH_START    0xC02A4580u     /* number of blocks reserved for the bootloader and the boot logo, hidden from DSK1: */
#define FLASH_WHOLE    0xC02A41BCu     /* 0: the driver adds FLASH_START to every sector number */

#define MAX_SECTOR     8192
#define SPARE          8
#define TRAILER        (SPARE + 1)     /* bytes that follow the data */

#endif
