# Memory dump

Copies the internal memory of the head unit to the SD card. The internal memory is only read.

| Stage | Source | Output |
|---|---|---|
| 1 | `DSK1:`, the whole internal disk | `disk.bin` |
| 2 | `\iNAND`, a second internal disk present on some units | `iNAND\`, `iNAND.txt` |
| 3 | Raw NAND chip, including the bootloader and the boot logo | `chip.bin`, `chip_spare.bin`, `driver.bin` |

Each file is read back from the card and compared by CRC-32. The MCU firmware is stored in another chip and is not included.

## Files

| File | Function |
|---|---|
| `dump.c` | Source of `dump.exe` |
| `reader.c`, `reader.h` | Source of `reader.dll`, which gives access to the raw chip |
| `RR_AUTORUN.mscr` | Starts `dump.exe` |
| `extract_disk.py` | Extracts the files from `disk.bin` |
| `simulate.py` | Test on the PC |

## Use

1. Build the tool with `make -C tools memory_dump` and copy the contents of `build/memory_dump` to the root of the card.
2. Insert the card and start the head unit. The dump starts by itself and shows the progress.
3. Wait for `Finished`. Then turn off the ignition and remove the card.
4. Check `Dump\log.txt`. `Dump\done.txt` is created only if every stage succeeded.
5. Copy the files to the PC and remove `RR_AUTORUN.mscr` from the card.

On the tested unit, the dump used 505 MB and took about 8 minutes `[car]`:

| File | Size | Time, with verification |
|---|---|---|
| `disk.bin` | 249 MB | 3 min 9 s |
| `chip.bin` | 256 MB | 4 min 33 s |

The dump runs once. `Dump\attempted.txt` prevents it from starting again, so that a failure does not repeat at every startup. To run it again, delete `attempted.txt` and `done.txt`. If `disk.bin` is complete, it is not copied again.

## Reading the dump

```
python tools/memory_dump/extract_disk.py private/disk.bin              lists the partitions
python tools/memory_dump/extract_disk.py private/disk.bin private/disk extracts the files
```

Partitions of the tested unit `[car]`:

| Partition | Type | Size | Contents |
|---|---|---|---|
| 1 | `21` | 41 MB | Windows, not extracted |
| 2 | `04`, FAT16 | 102 MB | `\NAND FLASH` |
| 3 | `12`, FAT16 | 93 MB | `\StaticStore` |
| 4 | `11` | 9 MB | Not extracted |

`chip_spare.bin` has 9 bytes for each sector of `chip.bin`: 8 bytes returned by the driver from the spare area and a status byte, 1 if the sector was read and 0 if it failed. Erased blocks may be reported as failed.

## Raw chip access

Windows does not expose the first blocks of the chip, which contain the bootloader. `dump.exe` loads `reader.dll` in the device manager, where it calls the read function of the NAND driver, `FMD_ReadSector`, at a fixed address.

The address is only valid for one version of the driver. Before the first call, `dump.exe` compares the checksum of the driver in memory with the known one. The driver is the same in system versions V1.68, V1.73, V1.74, V1.76 and V1.80. If it is different, the stage is skipped with the message `unknown NAND driver version` and `driver.bin` is kept for analysis.

`reader.dll` is registered in a volatile registry key, which is kept in RAM and removed at the end.

## Risks

> [!CAUTION]
> The dump contains contacts, Bluetooth data, the last GPS position and copyrighted software. Do not publish it.

- **System hang.** Stage 3 runs code inside Windows. On an unsupported system version, the driver check itself may hang the head unit. It is the last stage, so the previous files are already verified on the card. Turn off the ignition and restart.
- **Interrupted dump.** Turning off the ignition leaves incomplete files on the card. The internal memory is not affected.
- **Not a tested recovery method.** Writing a dump back to the head unit was not tested. No tool in this repository does it.
- **Other units.** `DSK1:` is assumed to be the internal disk. Check in `log.txt` that its size matches the internal memory and not the card.
