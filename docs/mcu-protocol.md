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
| `04` | Factory test request | Test number, length, data. Answered with `04`. Not observed | `[code 000fcbfc]` |
| `20` | Mute request | `00` restore audio, other values mute. `00` is sent when the engine starts | `[car]` |
| `23` | Audio source changed | 1 byte | `[code]` |
| `24` | Video source changed | 1 byte | `[code]` |
| `25` | Radio status | 4 bytes. Not observed | `[code]` |
| `26` | Parameter | Number, value and optionally maximum and default | `[car]` |
| `27`–`4B` | Vehicle-specific data | See [Vehicle-specific data](#vehicle-specific-data) | `[code]` |
| `81` | Ignition (ACC) | `02` when the key is turned off. See [Power off](#power-off) | `[car]` |
| `84` | Steering wheel key | Key code, count. The count is `00` for short presses | `[car]` |
| `85` | Analog input | Channel, value. Not observed | `[code]` |
| `8A` | Disc player status | Media, item, value. Items include title, track, time and disc type. Not observed | `[code]` |
| `90` | Handbrake | 1 byte. See [Handbrake](#handbrake) | `[car]` |
| `91` | Reverse gear | `01` engaged, `00` disengaged | `[car]`, `[code 00025040]` |
| `92` | Panel illumination | Bit 7: on. Bits 0–6: brightness. Optional second byte: maximum brightness | `[car]`, `[code 0001f674]` |
| `93` | Date and time | Year (2 bytes), month, day, hour, minute, second. Not observed | `[code]` |
| `94` | RDS data | The 4 blocks of an RDS group, 2 bytes each. Not observed | `[code 00117254]` |
| `A8` | Firmware version | Text | `[car]` |

On the tested unit, `92` carries a single byte: `64` with the lights off and `E4` with the lights on `[car]`.

Seat belt, windows, turn signals, paddle shifters, doors, mileage, temperature and fuel did not produce any frame `[car]`.

### Vehicle-specific data

None of these commands was observed on the tested unit. They likely require a CAN decoder `[hypothesis]`. Most are handled by `0012e054` `[code]`.

| Command | Function |
|---|---|
| `27` | Outside temperature `[code 00122b04]` |
| `28` | Climate control state `[code 00122b04]` |
| `29` | Doors, one bit each |
| `2A` | Vehicle settings, second format |
| `2B` | Tire pressure |
| `2D` | Trip computer, by item number |
| `2F` | Signed 15-bit value used with the reverse camera. Likely the steering angle `[hypothesis]` `[code 00025040]` |
| `30` | Range, refueling and consumption |
| `31`, `32` | Trips A and B: distance, consumption and speed |
| `34` | Vehicle settings |
| `36` | Vehicle alerts: state (1 byte) and number (2 bytes) `[code 0012de94]` |
| `37`–`39` | Three lines of text of the factory display |
| `3A` | State of the factory radio, disc changer, USB, iPod and other sources `[code 00127d30]` |
| `3B` | Parking sensors `[code 00025040]` |
| `3C` | Play a sound: number, repetitions and duration in units of 10 ms |
| `3E` | Telephone of the vehicle: state and number |
| `40` | Factory amplifier, up to 9 bytes |
| `41`, `42` | Consumption, instantaneous and by period |
| `43` | Trip computer, 10 bytes |
| `44` | Text of up to 18 characters |
| `45` | Climate control, second format `[code 00122b04]` |
| `46` | Compass, in degrees |
| `49` | Energy flow of hybrid vehicles, 5 bytes |
| `4A` | Hook state, sent to the main window |
| `4B` | Ford SYNC `[code 0012f8ec]` |

`2C` and `2E` are also handled, but their function was not identified. All other commands are only written to the debug log.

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

When the key is turned off, the MCU sends `FF AA 81 01 02 82` five times and the plain text `STATUS_SLEEP\r\n` every 100 ms until power is cut. The observed time between the first frame and power loss was 1.9 s `[car]`. The text is not framed, so the parser must resynchronize on `FF`. `DVD OPEN\r\n` was also received in this form, when the disc player was opened `[car]`.

`Manager.exe` responds with command `02`, payload `02`, once per second `[car]`.

### Handbrake

Only the value `01`, sent at startup, was observed. Operating the handbrake did not generate any frame `[car]`. The input may be permanently grounded on the tested installation `[hypothesis]`.

## Commands to the MCU

Names are taken from strings in `Manager.exe` `[code 000a9c84]`.

| Command | Name | Payload | Source |
|---|---|---|---|
| `01` | | Two 16-bit values and a flag, likely a touch position `[hypothesis]`. Specific models only | `[code 00097138]` |
| `02` | | `02`, sent during power off | `[car]` |
| `04` | | Reply to a factory test: test number, length, data | `[code 000ac240]` |
| `08` | `CMD_MEDIA_OPEN` | `01` DVD, `03` TV, `05` iPod, `20` music, `22` Bluetooth | `[car]` |
| `09` | `CMD_MEDIA_CONTROL` | `05` ejects the disc. `00 00 xx` closes a source: `01` DVD, `03` TV, `05` iPod, `08` radio, `20` music, `22` Bluetooth. Playback: `01` play, `02` pause, `03` next, `04` previous, followed by `00` and the source | `[car]`, `[code 000ac5e0]` for playback |
| `0A` | `CMD_MEDIA_INFO` | Type, 2 bytes, up to three texts and 2 optional bytes. Track information for external displays | `[code 000aba08]` |
| `0B` | `CMD_MEDIA_TITLE` | Text, in one of four encodings | `[code 000abc2c]` |
| `0C` | `CMD_MEDIA_TYPE` | Text of up to 8 characters | `[code 000ab85c]` |
| `11` | `CMD_BACK_LIGHT` | `00` off, `7F` on. Not observed: the tested unit controls the backlight through [GPIO](hardware.md#gpio) | `[code 000acf18]` |
| `15` | `CMD_AUDIO_PRE_VOL` | Source, volume | `[code 000acd8c]` |
| `18` | `CMD_OSD` | Item, state. `00` is the mute indicator and `02` another indicator | `[code 000acf7c, 000895a0]` |
| `19` | `CMD_OSD_BUTTON` | Number of the button. Meaning of `FF` not identified | `[code 000acf70, 0001f674]` |
| `1A` | `CMD_TOUCH_CLICK` | Horizontal and vertical position, from 0 to 255 across the screen, and the source on some models | `[code 000acfa4, 00026ab4]` |
| `20` | `CMD_MUTE` | `00` unmute, `01` mute. Not observed | `[code 000ad49c]` |
| `23` | `CMD_AUDIO_SWITCH` | `00` none, `01` Windows, `02` DVD, `03` radio, `05` phone, `07` TV, `0E` Bluetooth | `[car]` |
| `24` | `CMD_VIDEO_SWITCH` | `01` Windows, `04` TV, `06` rear camera. Not observed: `00` none, `02` DVD, `03` AV input. `05` and `07`–`0A` are also used, for unidentified sources | `[car]`, `[code 000ace1c]` |
| `25` | `CMD_RADIO` | See below | `[car]` |
| `26` | `CMD_PARAM` | Number, value. `0A 01` is sent when the DVD source opens. Parameter `00` is the volume on some models | `[car]`, `[code]` |
| `2A` | `CMD_CAR_SET2` | Number and up to 15 bytes | `[code 001266e4]` |
| `2B` | | `04` or `05`. Requests tire pressure data | `[code 0013420c, 00139bf8]` |
| `33` | | 1 byte and a 16-bit value. Likely related to the trip computer `[hypothesis]` | `[code 000ab774]` |
| `34` | | Vehicle settings, 6 bytes | `[code 0012660c]` |
| `35` | | Button of the factory display, `00` | `[code 000ad034]` |
| `3D` | `CMD_CAR_TEL` | Action, length, number. `01` with a number, `02` and `03` without | `[code 000abe90, 001359a8]` |
| `45` | `CMD_CLIMATE2` | Climate control: number and value, or 6 bytes for the departure time | `[code 000ab708, 00123d44]` |
| `46` | | `00` and the GPS heading (2 bytes), or `01` and `03` for the compass calibration | `[code 0012982c, 00135f4c]` |
| `47` | `CMD_NAVI` | Next turn: type, distance, unit and roundabout details | `[code 0002755c]` |
| `4B` | | Ford SYNC: `81 01` and a state, or `C6 02 A1` and a button | `[code 0012ff2c, 0012fdb0]` |
| `50` | | `5C`, requests the firmware version | `[car]`, `[code 0001f458]` |
| `93` | `CMD_DATE_TIME` | Local time: year (2 bytes, big-endian), month, day, hour, minute, second. Sent as type `BB`. Not observed | `[code 000abf2c, 000f7180]` |
| `95` | `CMD_LED_COLOR` | Color of the button lights, 3 bytes from the least significant, followed by one byte not initialized by `Manager.exe` | `[code 000ab7e8]` |

`CMD_RADIO` payloads are 4 bytes long:

| Payload | Function | Source |
|---|---|---|
| `01 03 xx 00` | Options. `xx` is `80` plus one bit per option | `[car]`, `[code 000ab4bc]` |
| `03 hh ll xx` | Tune. The frequency is a 16-bit big-endian value, in units of 10 kHz for FM and 1 kHz for AM. `22 2E` is 87.5 MHz. The last byte is not initialized by `Manager.exe` | `[car]` for FM, `[code 000ab5f4]` |

These are all the commands sent by `Manager.exe` 2.99.0, from a search for every call to the functions that build frames `[code]`. Some are only sent on specific models.

On the tested unit, volume is controlled through I2C and not through the MCU.

## Open questions

- Frame sent by the power button
- Conditions under which the MCU sends `02`
- Effect of `11`, `20` and `93` on the tested unit
- Functions marked as not identified. See [Coverage](coverage.md)
