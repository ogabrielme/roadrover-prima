# Tools

| Tool | Runs on | Purpose |
|---|---|---|
| [recorder](recorder/README.md) | Head unit | Records the serial, I2C and GPIO traffic of `Manager.exe` |
| [memory_dump](memory_dump/README.md) | Head unit | Dumps the internal disk and the raw NAND chip |
| [file_collector](file_collector/README.md) | Head unit | Copies the internal files, the registry and system information |
| [firmware](firmware/README.md) | PC | Reads system images, `Manager.exe` and `LANG.DLL` |
| [ghidra](ghidra/README.md) | PC | Names functions and decompiles `Manager.exe` in Ghidra |
| [simulator](simulator/wince.py) | PC | Partial Windows CE used to test the tools above |

No tool in this directory sends its own commands to the MCU, the Bluetooth module or the audio and video chips.

## Requirements

- Python 3.9 or later. The simulator and `list_texts.py` also require [Unicorn](https://www.unicorn-engine.org/): `pip install unicorn`.
- [CeGCC](https://github.com/MaxKellermann/cegcc-build), on Linux or WSL, to build the head unit tools. Tested with GCC 9.3.
- An SD card formatted as FAT32.
- System version V1.73 or later, for `RR_AUTORUN.mscr`. See [Autorun](../docs/boot-and-recovery.md#autorun).

## Build

```
make -C tools
```

The compiler is expected in `~/cegcc`. For another location, set `CROSS`, for example `make -C tools CROSS=/opt/cegcc/bin/arm-mingw32ce-`.

Each tool goes to `build/<tool>`, with the same folders it has on the SD card. The contents of that folder go to the root of the card. Only one tool can be on the card at a time, since all of them use `RR_AUTORUN.mscr`.

## Test

```
python tools/recorder/simulate.py
python tools/memory_dump/simulate.py
python tools/file_collector/simulate.py
```

The simulator runs the compiled ARM code on the PC and stops at any write outside the SD card.

| Tool | Simulator | Head unit |
|---|---|---|
| recorder | Passed | A previous build recorded two sessions. Only names and paths changed since then |
| memory_dump | Passed | A previous build dumped and verified the whole memory. Names, messages and a disk size check changed since then |
| file_collector | Passed | Not tested. Rewritten from a program that ran on the head unit |

## General precautions

> [!WARNING]
> The tools were used on a single head unit. See [Tested hardware](../README.md#tested-hardware).

- Run the tools with the vehicle parked. The tool covers the screen, so the reverse camera may not be visible.
- Keep the ignition on until the tool finishes.
- To stop a tool, turn off the ignition, remove the card and restart. The head unit then starts normally.
- The output contains personal data and files from the manufacturer. Do not publish it. The `private` folder at the root of the repository is ignored by git and can hold these files.
