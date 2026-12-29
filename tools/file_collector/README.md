# File collector

Copies the files of the internal storage to the SD card and records the state of the system. The internal storage is only read.

It is faster and simpler than a [memory dump](../memory_dump/README.md) and does not depend on the version of the system, but it does not include the bootloader or the parts of Windows stored in ROM.

| Output | Contents |
|---|---|
| `StaticStore\` | `\StaticStore`, with `Manager.exe`, `LANG.DLL` and the skins |
| `NAND FLASH\` | `\NAND FLASH`, with the settings and user data |
| `Windows\` | Readable files of `\Windows` |
| `info.txt` | Windows version, display, memory, disks, open windows and processes |
| `tree.txt` | Every file and folder, with size and attributes |
| `registry.txt` | `HKEY_LOCAL_MACHINE` and `HKEY_CURRENT_USER` |
| `errors.txt` | What was not copied, and the totals |

The text files are in UTF-16.

## Use

1. Build the tool with `make -C tools file_collector` and copy the contents of `build/file_collector` to the root of the card.
2. Insert the card and start the head unit. The collection starts by itself and shows the progress.
3. Wait for `Finished`. Then turn off the ignition and remove the card.
4. Check `Collector\errors.txt`.
5. Copy the files to the PC and remove `RR_AUTORUN.mscr` from the card.

The collection runs once. To run it again, delete `Collector\done.txt`.

## Limits

- Total of 450 MB, and 64 MB per file. What exceeds them is listed in `errors.txt`.
- Modules of `\Windows` stored in ROM cannot be copied as files. Failures in this folder are expected. To obtain them, use [rom.py](../firmware/README.md) with a system image.
- Files in use may fail to copy.

## Risks

> [!CAUTION]
> The output contains contacts, Bluetooth data, the last GPS position (`gpspara*.bin`) and copyrighted software. The registry may contain network names and passwords. Do not publish it.

- **Not tested on the head unit.** This version ran only in the simulator. It uses only read functions on the internal storage and refuses to run outside the SD card.
- **Not a complete backup.** Before any change to the internal storage, also make a [memory dump](../memory_dump/README.md).
