# MCU protocol

The MCU is a separate microcontroller that handles the steering wheel buttons, ignition, reverse gear, panel illumination and video switching. It communicates with Windows through a serial port.

Source tags (`[car]`, `[code]`, `[hypothesis]`) are defined in the [README](../README.md#conventions). Function addresses refer to `Manager.exe` 2.99.0. Commands and payload bytes are hexadecimal.

## Serial port

`COM2:`, 38400 baud, 8 data bits, no parity, 1 stop bit, DTR disabled `[car]`, `[code 0001f458, 000ad638]`. The port is opened for exclusive access, so `Manager.exe` must be closed first.

## Frame format

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Sync, `FF` |
| 1 | 1 | Type: `AA` requests an acknowledgement, `BB` does not |
| 2 | 1 | Command |
| 3 | 1 | Payload length, *n* (up to 250) |
| 4 | *n* | Payload |
| 4 + *n* | 1 | Checksum: XOR of command, length and payload |

The acknowledgement is a 4-byte frame without a checksum: `FF 55 <command> 01` `[code 000a9b50, 000ac2fc]`, `[car]`.

### Retransmission

- `Manager.exe` waits 3 s for an acknowledgement and retransmits up to 3 times. Other commands remain queued in the meantime `[code 000aa530]`.
- The MCU acknowledges in less than 100 ms `[car]`.
- `Manager.exe` was not observed acknowledging frames sent by the MCU `[car]`.
- The MCU sends `20`, `26`, `81`, `90` and `91` five times. The interval is 50 ms for `20`, `26`, `90` and `91` `[car]`. Receivers must tolerate duplicates.

## Initialization

1. Open the port.
2. Send `FF AA 50 01 5C 0D`. `Manager.exe` repeats it every 2 s, up to 5 times, until it receives a reply `[code 0001f458]`.
3. The MCU acknowledges with `FF 55 50 01` and sends its version as text in command `A8`. The first reply arrived in 45 ms `[car]`.
4. The MCU then reports illumination (`92`), reverse gear (`91`), handbrake (`90`) and parameter `50` (`26`) `[car]`.

No periodic keep-alive was found `[code]`. The head unit stayed on for several minutes with `Manager.exe` frozen `[car]`.

## Commands from the MCU

Dispatched by `000aa7e8`.

| Command | Function | Payload | Source |
|---|---|---|---|
| `02` | Power | 1 byte | `[code]` |
| `20` | Mute request | `00` restore audio, other values mute. `00` is sent when the engine starts | `[car]` |
| `23` | Audio source changed | 1 byte | `[code]` |
| `24` | Video source changed | 1 byte | `[code]` |
| `26` | Parameter | Number, value and optionally maximum and default | `[car]` |
| `30`–`4B` | Vehicle-specific data | Not observed. Likely requires a CAN decoder `[hypothesis]` | `[code 0012e054]` |
| `81` | Ignition (ACC) | `02` when the key is turned off. See [Power off](#power-off) | `[car]` |
| `84` | Steering wheel key | Key code, count. The count is `00` for short presses | `[car]` |
| `85` | Analog input | Channel, value. Not observed | `[code]` |
| `90` | Handbrake | 1 byte. See [Handbrake](#handbrake) | `[car]` |
| `91` | Reverse gear | `01` engaged, `00` disengaged | `[car]`, `[code 00025040]` |
| `92` | Panel illumination | Bit 7: on. Bits 0–6: brightness. Optional second byte: maximum brightness | `[car]`, `[code 0001f674]` |
| `93` | Date and time | Year (2 bytes), month, day, hour, minute, second. Not observed | `[code]` |
| `94` | Parking sensors `[hypothesis]` | 8 bytes. Not observed | `[code]` |
| `A8` | Firmware version | Text | `[car]` |

On the tested unit, `92` carries a single byte: `64` with the lights off and `E4` with the lights on `[car]`.

Seat belt, windows, turn signals, paddle shifters, doors, mileage, temperature and fuel did not produce any frame `[car]`.

### Steering wheel keys

Payload of command `84` `[car]`, `[code 0001cd18]`:

| Code | Key |
|---|---|
| `01` | Volume up |
| `02` | Volume down |
| `06` | Mode |
| `20` | Next |
| `21` | Previous |

Each press generates a single frame. Example, next track:

```
FF AA 84 02 20 00 A6
```

### Power off

When the key is turned off, the MCU sends `FF AA 81 01 02 82` five times and the plain text `STATUS_SLEEP\r\n` every 100 ms until power is cut. The observed time between the first frame and power loss was 1.9 s `[car]`. The text is not framed, so the parser must resynchronize on `FF`.

`Manager.exe` responds with command `02`, payload `02`, once per second `[car]`.

### Handbrake

Only the value `01`, sent at startup, was observed. Operating the handbrake did not generate any frame `[car]`. The input may be permanently grounded on the tested installation `[hypothesis]`.

## Commands to the MCU

Names are taken from strings in `Manager.exe` `[code 000a9c84]`.

| Command | Name | Payload | Source |
|---|---|---|---|
| `02` | | `02`, sent during power off | `[car]` |
| `08` | `CMD_MEDIA_OPEN` | `01` DVD, `03` TV, `05` iPod, `20` music, `22` Bluetooth | `[car]` |
| `09` | `CMD_MEDIA_CONTROL` | `05` ejects the disc. `00 00 xx` closes a source: `01` DVD, `03` TV, `05` iPod, `08` radio, `20` music, `22` Bluetooth | `[car]` |
| `11` | `CMD_BACK_LIGHT` | `00` off, `7F` on. Not observed: the tested unit controls the backlight through [GPIO](hardware.md#gpio) | `[code 000acf18]` |
| `20` | `CMD_MUTE` | `00` unmute, `01` mute. Not observed | `[code 000ad49c]` |
| `23` | `CMD_AUDIO_SWITCH` | `00` none, `01` Windows, `02` DVD, `03` radio, `05` phone, `07` TV, `0E` Bluetooth | `[car]` |
| `24` | `CMD_VIDEO_SWITCH` | `01` Windows, `04` TV, `06` rear camera. Not observed: `00` none, `02` DVD, `03` AV input. `05` and `07`–`0A` are also used, for unidentified sources | `[car]`, `[code 000ace1c]` |
| `25` | `CMD_RADIO` | See below | `[car]` |
| `26` | `CMD_PARAM` | Number, value. `0A 01` is sent when the DVD source opens. Parameter `00` is the volume on some models | `[car]`, `[code]` |
| `50` | | `5C`, requests the firmware version | `[car]`, `[code 0001f458]` |
| `93` | `CMD_DATE_TIME` | Local time: year (2 bytes, big-endian), month, day, hour, minute, second. Sent as type `BB`. Not observed | `[code 000abf2c, 000f7180]` |

`CMD_RADIO` payloads are 4 bytes long:

| Payload | Function | Source |
|---|---|---|
| `01 03 xx 00` | Options. `xx` is `80` plus one bit per option | `[car]`, `[code 000ab4bc]` |
| `03 hh ll xx` | Tune. The frequency is a 16-bit big-endian value, in units of 10 kHz for FM and 1 kHz for AM. `22 2E` is 87.5 MHz. The last byte is not initialized by `Manager.exe` | `[car]` for FM, `[code 000ab5f4]` |

The following commands are named in `Manager.exe` but were not analyzed: `0A` `CMD_MEDIA_INFO`, `0B` `CMD_MEDIA_TITLE`, `0C` `CMD_MEDIA_TYPE`, `15` `CMD_AUDIO_PRE_VOL`, `18` `CMD_OSD`, `19` `CMD_OSD_BUTTON`, `1A` `CMD_TOUCH_CLICK`, `2A` `CMD_CAR_SET2`, `3D` `CMD_CAR_TEL`, `45` `CMD_CLIMATE2`, `47` `CMD_NAVI`, `95` `CMD_LED_COLOR`.

On the tested unit, volume is controlled through I2C and not through the MCU.

## Open questions

- Frame sent by the power button
- Conditions under which the MCU sends `02`
- Effect of `11`, `20` and `93` on the tested unit
- Payloads of the commands that were not analyzed
