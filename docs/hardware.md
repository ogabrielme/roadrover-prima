# Hardware

Source tags (`[car]`, `[code]`, `[hypothesis]`) are defined in the [README](../README.md#conventions). Function addresses refer to `Manager.exe` 2.99.0. Chip addresses, registers and control codes are hexadecimal.

## Platform

| Component | Details | Source |
|---|---|---|
| Processor | SiRF Prima, ARM11 | `[car]` |
| Memory | 199 MB visible to Windows, about 134 MB free with `Manager.exe` running | `[car]` |
| Operating system | Windows CE 6.0 build 3122, BSP `PrimaCE6EVB_Rel9.04.5.10` | `[car]` |
| Display | 800×480, RGB565, 60 Hz, resistive touch | `[car]` |
| Board | `PT1.2-MV1.0-SW860A-R` (case label) | `[car]` |

The system image includes MortScript, `explorer.exe` and an OpenGL ES library (`libGLES_CM.dll`, not tested). It does not include `cmd.exe` `[car]`.

## Storage

| Path | Contents | Size |
|---|---|---|
| `\StaticStore` | Factory application, in `I9` | 93 MB |
| `\NAND FLASH` | Settings | 102 MB |
| `\iNAND` | User media, on a separate device (`DSK2:`) | 3,772 MB |
| `\Storage Card` | SD card | |
| `\USB Disk` | USB mass storage | |

`\StaticStore` and `\NAND FLASH` share one NAND chip (`DSK1:`) with Windows and the registry. The chip has 2,048 blocks of 128 KB. Windows exposes 127,488 sectors of 2,048 bytes, equivalent to 1,992 blocks, and hides the other 56 `[car]`.

Start of the raw chip, from a [memory dump](../tools/memory_dump/README.md) of the tested unit `[car]`:

| Blocks | Contents |
|---|---|
| 0–7 | First stage loader (`NBOOT v8.1`), one copy per block |
| 8–11 | Table of contents of the loader (`NTOC`), one per block |
| 12–13 | Bootloader (EBOOT) |
| 14–19 | Empty |
| 20–25 | Boot logo, 800×480, RGB565, without a header |
| 26 onwards | Start of the area exposed as `DSK1:` |

The remaining hidden blocks are likely reserved to replace defective ones `[hypothesis]`.

Sequential read throughput `[car]`:

| Device | MB/s |
|---|---|
| SD card | 4.7 |
| `\StaticStore` | 10.9 |
| USB mass storage, 256 KB requests | 13.7 |

USB throughput is limited by the head unit. Each request takes at least 3 ms, so requests of 16 KB or less do not exceed 5.1 MB/s.

## Serial ports

| Port | Device | Parameters | Source |
|---|---|---|---|
| `COM0:` | Bluetooth module | 115200 8E1, BCSP | `[car]`, `[code 00065a3c]` |
| `COM2:` | [MCU](mcu-protocol.md) | 38400 8N1 | `[car]`, `[code 0001f458]` |
| `COM3:` | iPod | 19200 | `[car]` |
| `COM8:` | GPS receiver | Shared through `gpsapi.dll` and `COM1:` | `[car]` |

`Manager.exe` opens `COM0:` and `COM2:` for exclusive access. Other programs can only open them after it is closed.

Other devices can be connected to ports set in the `Config.ini` of `Manager.exe`. All are disabled (`-1`) on the tested unit `[car]`:

| Setting | Device | Parameters | Source |
|---|---|---|---|
| `hud_port` | Head-up display, with the [frame format of the MCU](mcu-protocol.md#frame-format) | 57600 | `[code 00130e78]` |
| `car_device_port` | Mouse of the vehicle, with the same frame format | 38400 | `[code 001318f4]` |
| `bd_port` | `TD3017A` module | 9600 | `[code 00136bac]` |
| `car_recorder_port` | Dash camera, `STK` or `Zoran` | Not analyzed | `[code 00131068]` |
| `tpms_com_port` | Tire pressure receiver, several models | Not analyzed | `[code 001314c8]` |
| `dab_port` | Digital radio (DAB) | Not analyzed | `[code 0001e8a0]` |

## USB

The USB port is a high speed host `[car]`. Client drivers follow the Windows CE model and can be loaded from the SD card. In this section, `[code]` refers to `usbd.dll`, `bthusb.dll` and `btd.dll` of system version V1.74.

A driver is a DLL that exports `USBDeviceAttach`, `USBInstallDriver` and `USBUnInstallDriver`. Its path is set in the value `DLL` of the following key, under `HKEY_LOCAL_MACHINE` `[car]`:

```
Drivers\USB\LoadClients\<vendor ID, in decimal>\Default\Default\<name>
```

- A key created with `REG_OPTION_VOLATILE` is sufficient. It remains only in memory and is not written to the internal storage `[car]`.
- The key of the vendor takes precedence over the key of the device class `[car]`.
- The table of functions passed to `USBDeviceAttach` has the order documented for [`USB_FUNCS`](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ee486704(v=winembedded.60)). Control, bulk and interrupt transfers were used on the tested unit `[code]`, `[car]`.
- When a device is removed, `usbd.dll` cancels the pending transfers, for up to 10 s, before notifying the driver `[code]`. With two reads pending, a driver did not receive the notification `[car]`.

The structures returned by `lpGetDeviceInfo` have the documented members, but the elements of three arrays are 4 bytes larger `[code]`, `[car]`:

| Structure | Size of the documented members (decimal) | Size on the unit (decimal) |
|---|---|---|
| `USB_CONFIGURATION` | 28 | 32 |
| `USB_INTERFACE` | 24 | 28 |
| `USB_ENDPOINT` | 16 | 20 |

### Bluetooth adapters

A USB Bluetooth 5.3 adapter (Actions ATS2851, `10D7:B012`), powered by the port, answered standard HCI commands in about 15 ms, discovered devices and accepted connections from a phone. A driver loaded from the SD card was used. Pairing was not completed, because the test did not include an SDP server, and audio was not tested `[car]`.

> [!CAUTION]
> The registry assigns the Bluetooth driver of Windows, `bthusb.dll`, to all adapters of class `224_1_1` `[car]`. It uses `btd.dll`, which writes to the registry in the internal storage `[code]`. Register a driver for the vendor of the adapter before connecting it.

## I2C

| Bus | Address (7-bit) | Device | Source |
|---|---|---|---|
| `I2C1:` | `10` | AKM, audio input selector | `[code 001e4968]` |
| `I2C1:` | `1C` | SAF7741, audio DSP and radio | `[code 001e8e6c]` |
| `I2C1:` | `45` | TW88, video | `[car]` |
| `I2C1:` | `6C` | TDA7801, amplifier | `[car]` |
| `I2C2:` | `1A` | Audio converter | `[car]` |
| `I2C2:` | `10`, `11` | Apple authentication coprocessor, probed by `Manager.exe`. No response on the tested unit | `[code 001d1344]`, `[car]` |

`Manager.exe` also supports the devices below, used on other models. None appeared in the recordings of the tested unit `[car]`:

| Bus | Address (7-bit) | Device | Source |
|---|---|---|---|
| `I2C1:` | `34` | TAS3204, audio DSP | `[code 001e3c58]` |
| `I2C1:` | `44` | TDA7419, audio processor | `[code 001efc10]` |
| `I2C1:` | `46` | TDA7415, audio processor | `[code 001e3440]` |
| `I2C1:` | `61` | Radio tuner | `[code 001ee53c]` |
| `I2C1:` | `48` | Input selector called `R2S`, used when the AKM is absent | `[code 001eacec, 0008ff54]` |
| `I2C1:` | `52` | Not identified | `[code 001e8dbc]` |
| `I2C2:` | `1F` | Audio codec, used for navigation | `[code 001a3dcc]` |

Transfers use `DeviceIoControl` with control code `220004`. The input buffer is `NULL`, and the 60-byte request below is passed as the output buffer `[code 0019ed74, 0019eed8, 0019f3d4]`. All fields are 32 bits wide.

| Offset (decimal) | Field |
|---|---|
| 0 | Address with the write bit: `address << 1` |
| 4 | Address with the read bit: `address << 1 \| 1` |
| 8 | Pointer to the read sequence, or `NULL` |
| 12 | Read sequence length |
| 16 | Pointer to the write sequence, or `NULL` |
| 20 | Write sequence length |
| 24 | Reserved, 16 bytes, zero |
| 40 | Clock in Hz |
| 44 | Register. The least significant byte is sent first |
| 48 | Direction: 0 write, 1 read |
| 52 | Pointer to the data |
| 56 | Data length |

The sequence describes the bus signals of each step and depends on the register width:

| Register width | Clock | Write sequence | Read sequence | Used by |
|---|---|---|---|---|
| 8 bits | 100 kHz | `A1 23 64` | `A1 63 A2 54` | All others |
| 24 bits | 200 kHz | `A1 23 23 23 64` | `A1 23 23 23 A2 54` | SAF7741 |

A successful return does not confirm that the device received the data: writes sent to the wrong bus also completed without error `[car]`.

## GPIO

GPIO is accessed through `RDO1:` with control code `220404` and four 32-bit values: group, pin (both in decimal below), direction (1 output, 0 input) and level `[code 0019e838, 0019e89c]`.

| Group | Pin | Function | Source |
|---|---|---|---|
| 0 | 7 | Backlight. Output low turns it off, input turns it on. Touch remains active while off | `[code 001a3a24, 001a39e8]`, `[car]` |
| 0 | 6 | Set to output 0 by the model `I64P3` only | `[code 0007d010]` |
| 2 | 0, 7 | Pulses sent to pin 7, followed by a change of direction of pin 0. Function not identified | `[code 001a3c20]` |
| 2 | 4 | Input. Bluetooth module variant: 0 ROM, 1 Flash | `[code 001a3c8c]` |
| 2 | 5 | Audio path: 1 external input, 0 Windows | `[car]` |
| 2 | 6 | Output, set before the Bluetooth module is detected. Function not identified | `[code 001a3c8c]` |
| 2 | 8 | Mute: 1 muted, 0 unmuted | `[code 001a3960, 001a39a8]`, `[car]` |
| 2 | 17, 18 | Inputs. Transfers to the Apple coprocessor wait until both are 0 | `[code 001cefc4]` |

## Panel buttons

Panel buttons are reported by Windows, not by the MCU. The named event `Roadrover_Key_Event` is signaled on each change, and `GetEventData` (`coredll.dll`, ordinal 1527) returns a 32-bit value: channel in the upper 16 bits, value in the lower 16 bits. `FFF` indicates release `[code 0019e92c, 0007a3b0]`.

Values and ranges below are decimal and come from the `I60LE` table at `003b5400`:

| Channel | Value | Accepted range | Button |
|---|---|---|---|
| 1 | 1 / 2 | | Left knob, next / previous |
| 2 | 1 / 2 | | Right knob, volume up / down |
| 3 | 4 | 0–50 | Eject |
| 3 | 122 | 60–180 | Menu |
| 3 | 239 | 190–500 | Play / pause |
| 3 | 844 | 550–950 | Bluetooth |
| 4 | 122 | 0–300 | Navigation |
| 4 | 602 | 310–750 | Sound settings |

- The value repeats every 115 ms while a button is held `[car]`. `Manager.exe` detects a long press at the 13th repetition `[code 0007a3b0]`.
- Each knob event is one step. Steps can arrive 30 ms apart, and the event only holds the latest value, so the waiting thread needs high priority `[car]`.
- The power button is reported by the MCU, with command [`02`](mcu-protocol.md#power-off) `[car]`.

## GPS

Position data is available through the standard GPS Intermediate Driver: `GPSOpenDevice` and `GPSGetPosition`, with a version 1 `GPS_POSITION` structure of 344 bytes `[code 0012982c, 0012a448]`.

The first date reported after a cold start can be 1,024 weeks in the past, due to the GPS week number rollover. It was corrected 1 to 58 s later `[car]`. Dates should be validated before use.

## Rear connectors

Labels printed on the case `[car]`:

| No. | Label |
|---|---|
| 1 | `Front Cam.In` |
| 2 | `Ext.MIC In` |
| 3 | `4CH Audio Out` |
| 4 | `Middle/Bass` |
| 5 | `AVIN1/Ext.TV In` |
| 6 | `Ext.Comm.Port (Uart)` |
| 7 | `SWC_AD1/2`, `AUX IN`, `CAN2`, `BRAKE` |
| 8 | `IPOD` |
| 9 | `V.Out` |
| 10 | `USB` |
| 11 | `Rear Cam.In` |

## CarPlay feasibility

Wired CarPlay directly on the head unit is not practical on the tested hardware:

- The Apple authentication coprocessor did not respond on either address `[car]`.
- Software decoding of H.264 High profile with CABAC at 800×480 reached 6 to 11 frames per second, including color conversion and display `[car]`.
- The bundled decoders, `h264decdll.dll` and `voH264Dec.dll`, do not contain CABAC tables `[code]`.
