# Firmware scripts

Python scripts that read files from the manufacturer on the PC. The input files are not modified and are not included in this repository. They can be obtained from the user's own device with [file_collector](../file_collector/README.md) or [memory_dump](../memory_dump/README.md). System images are listed in the [firmware archive index](../../docs/firmware-archive.md).

| Script | Input | Output |
|---|---|---|
| `rom.py` | `NK.bin`, `TINYNK.bin` | Modules and files of a system image |
| `list_exports.py` | `NK.bin`, `TINYNK.bin` | Functions exported by a module, with ordinal and address |
| `read_address.py` | `Manager.exe` | Value or text at an address |
| `list_texts.py` | `LANG.DLL` | Texts of the interface, in 24 languages |

Tested with system images V1.68, V1.73, V1.74 and V1.80 and with `LANG.DLL` of versions 2.93.2, 2.99.0 and 3.00.5.

## System images

```
python tools/firmware/rom.py private/NK.bin                              lists the contents
python tools/firmware/rom.py private/TINYNK.bin private/rom flashdrv.dll extracts a module
```

A module in ROM has no executable header. Each section goes to a raw file, with the address in the file name. The base address, needed to load it in Ghidra, is printed. Compressed sections are extracted without decompression.

## Names of the Windows functions

`Manager.exe` imports `coredll.dll` by ordinal, so Ghidra shows `Ordinal_168` instead of `CreateFileW`. The names are in the export table of `coredll.dll`:

```
python tools/firmware/list_exports.py private/TINYNK.bin coredll.dll
python tools/firmware/list_exports.py private/TINYNK.bin coredll.dll --json > private/coredll.json
```

## Values and texts of `Manager.exe`

```
python tools/firmware/read_address.py private/Manager.exe 3b5400 u32 6
python tools/firmware/read_address.py private/Manager.exe 2cffd8 text
```

The address is the one shown in the decompiled code. Variables without an initial value are not in the file.

## Texts of the interface

```
python tools/firmware/list_texts.py private/LANG.DLL
```

Each line has the number passed by `Manager.exe` to `GetLangString`, the internal name and the text. The internal names help to identify functions in the decompiled code. The language is selected by number, from 1 to 24: `list_texts.py private/LANG.DLL 9` lists the texts in Spanish. Texts without a translation are in English.

`GetLangString` runs on an emulated processor. The DLL is not loaded by the PC.

## Risks

- **Untrusted files.** Files from forums and file hosts may contain malware. These scripts only read them, but the original packages often include Windows executables. Scan them and do not run them.
- **Copyright.** The extracted files belong to their owners. Do not add them to this repository.
- **Different versions.** Addresses change between versions of `Manager.exe`. The ones in this documentation refer to 2.99.0.
