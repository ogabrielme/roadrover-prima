# roadrover-prima

Reverse engineering of Roadrover car head units based on the SiRF Prima platform and Windows CE 6.0.

This repository documents the hardware interfaces and serial protocols used by the factory application, `Manager.exe`, and provides tools to capture, dump and analyze them. It is intended for repair, research and the development of replacement software.

## Hardware interfaces

| Interface | Device | Parameters |
|---|---|---|
| `COM0:` | CSR BlueCore5 Bluetooth module | 115200 8E1, BCSP |
| `COM2:` | Vehicle microcontroller (MCU) | 38400 8N1 |
| `COM3:` | iPod | 19200 |
| `COM8:` | GPS receiver | Shared through `gpsapi.dll` |
| `I2C1:`, `I2C2:` | Audio and video chips | 100 kHz, 200 kHz for the SAF7741 |
| `RDO1:` | Processor GPIO | |

## Documentation

| Document | Contents |
|---|---|
| [Hardware](docs/hardware.md) | Storage, serial ports, USB, I2C, GPIO, panel buttons, GPS |
| [MCU protocol](docs/mcu-protocol.md) | Steering wheel buttons, reverse gear, illumination, power, radio, parameters |
| [Vehicle data](docs/vehicle-data.md) | Climate control, doors, trip computer, tires, parking sensors, Ford SYNC |
| [Vehicle alerts](docs/vehicle-alerts.md) | Alert numbers sent by the vehicle |
| [Bluetooth protocol](docs/bluetooth-protocol.md) | Calls, phone book, music control, track metadata |
| [Audio](docs/audio.md) | Source selection, volume, equalizer, SAF7741 registers |
| [Video](docs/video.md) | Source switching, reverse camera, TW88 registers |
| [Boot process and recovery](docs/boot-and-recovery.md) | Autorun, custom software, backup, recovery |
| [Analyzing `Manager.exe`](docs/analyzing-manager.md) | Method, starting points and a complete example |
| [Coverage](docs/coverage.md) | Status of each command, message and chip: confirmed, read in the code, partial or unknown |
| [Firmware archive index](docs/firmware-archive.md) | System images, interface packages and documents available on third-party sites |

## Tools

| Tool | Purpose |
|---|---|
| [Recorder](tools/recorder/README.md) | Records the serial, I2C and GPIO traffic of `Manager.exe` |
| [Memory dump](tools/memory_dump/README.md) | Copies the internal disk and the raw NAND chip |
| [File collector](tools/file_collector/README.md) | Copies the internal files, the registry and system information |
| [Firmware scripts](tools/firmware/README.md) | Read system images, `Manager.exe` and `LANG.DLL` |
| [Ghidra scripts](tools/ghidra/README.md) | Name functions and decompile `Manager.exe` |
| [Examples](examples/README.md) | C code for the MCU, Bluetooth transport, I2C and GPIO |

Not every tool was tested on the head unit in its current version. Requirements, build instructions and test status are in [tools](tools/README.md) and [examples](examples/README.md).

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

Corrections and results from other models can be reported in the [issues](https://github.com/ogabrielme/roadrover-prima/issues). Do not attach memory dumps, recordings or files from the manufacturer: they contain personal data or copyrighted material.

## Conventions

Each finding is tagged with its source:

| Tag | Meaning |
|---|---|
| `[car]` | Observed on the head unit |
| `[code]` | Derived from static analysis of the factory software, mainly `Manager.exe`, with the function address when available |
| `[hypothesis]` | Not verified |

## Safety

> [!WARNING]
> Incorrect commands or firmware can permanently damage the head unit. Use this material at your own risk.

- Dump the internal memory before making any change.
- Run software from the SD card and avoid writing to the internal storage.
- Never flash MCU firmware from a different model. The MCU is a separate chip and cannot be restored by the recovery procedures documented here.

## Legal

This repository contains no firmware, binaries or decompiled code from the manufacturer. Tools that require these files operate on copies supplied by the user.

This project is not affiliated with or endorsed by Roadrover, Mitsubishi Motors or any other company mentioned. All trademarks belong to their respective owners.

Portions of the analysis and documentation were produced with AI assistance.

## License

[MIT](LICENSE)
