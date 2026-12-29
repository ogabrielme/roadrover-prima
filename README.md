# roadrover-prima

Reverse engineering of Roadrover car head units based on the SiRF Prima platform and Windows CE 6.0.

This repository documents the hardware interfaces and serial protocols used by the factory application, `Manager.exe`, and provides tools to capture, dump and analyze them. It is intended for repair, research and the development of replacement software.

**Status:** work in progress. Documents and tools are being added.

## Hardware interfaces

| Interface | Device | Parameters |
|---|---|---|
| `COM0:` | CSR BlueCore5 Bluetooth module | 115200 8E1, BCSP |
| `COM2:` | Vehicle microcontroller (MCU) | 38400 8N1 |
| `COM3:` | iPod | 19200 |
| `COM8:` | GPS receiver | Shared through `gpsapi.dll` |
| `I2C1:`, `I2C2:` | Audio and video chips | 100 kHz, 200 kHz for the SAF7741 |
| `RDO1:` | Processor GPIO | |

## Contents

| Topic | Status |
|---|---|
| [Hardware](docs/hardware.md): storage, serial ports, I2C, GPIO, panel buttons, GPS | Available |
| [MCU protocol](docs/mcu-protocol.md): steering wheel buttons, reverse gear, lights, power | Available |
| [Boot process and recovery](docs/boot-and-recovery.md): autorun, custom software, backup | Available |
| [Bluetooth protocol](docs/bluetooth-protocol.md): calls, phone book, music control, track metadata | Available |
| [Audio](docs/audio.md): source selection, volume, equalizer, SAF7741 registers | Available |
| [Video](docs/video.md): source switching, reverse camera, TW88 | Available |
| [Analyzing `Manager.exe`](docs/analyzing-manager.md): method, starting points and a complete example | Available |
| [Firmware archive index](docs/firmware-archive.md): system images, interfaces, documents and tools | Available |
| [Recorder](tools/recorder/README.md): serial, I2C and GPIO traffic of `Manager.exe` | Available |
| [Memory dump](tools/memory_dump/README.md): internal disk and raw NAND chip | Available |
| [File collector](tools/file_collector/README.md): internal files, registry and system information | Available |
| [Firmware scripts](tools/firmware/README.md): system images, `Manager.exe` and `LANG.DLL` | Available |
| [Ghidra scripts](tools/ghidra/README.md): function names and decompilation | Available |
| [Examples](examples/README.md): C code for the MCU, BCSP, I2C and GPIO | Available |

Requirements, build instructions and test status of the tools are in [tools](tools/README.md).

## Tested hardware

| Component | Version |
|---|---|
| Vehicle | Mitsubishi Lancer |
| Operating system | Windows CE 6.0 build 3122, `EN-PRIMA-256-V1.76` |
| `Manager.exe` | 2.99.0 (I9) |
| MCU firmware | `I60LERI7NSH3R--V1.10` |
| Bluetooth module | BC05, Flash variant |
| Display | 800×480 |

Testing was limited to this unit. Commands, addresses and chips may differ on other models and firmware versions.

## Conventions

Each finding is tagged with its source:

| Tag | Meaning |
|---|---|
| `[car]` | Observed on the head unit |
| `[code]` | Derived from static analysis of `Manager.exe`, with the function address when available |
| `[hypothesis]` | Not verified |

## Safety

> [!WARNING]
> Incorrect commands or firmware can permanently damage the head unit. Use this material at your own risk.

- Dump the internal memory before making any change.
- Run software from the SD card and avoid writing to the internal storage.
- Never flash MCU firmware from a different model. The MCU is a separate chip and cannot be restored by the recovery procedures documented here.

## Legal

This repository contains no firmware, binaries or decompiled code from the manufacturer. Tools that require these files operate on a copy extracted from the user's own device.

This project is not affiliated with or endorsed by Roadrover, Mitsubishi Motors or any other company mentioned. All trademarks belong to their respective owners.

Portions of the analysis and documentation were produced with AI assistance.

## License

[MIT](LICENSE)
