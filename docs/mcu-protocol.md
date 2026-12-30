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
| `02` | Power button | `02` when the unit is turned off by the button. `Manager.exe` ignores the value, saves its state, waits 1 s and answers `02 02`. See [Power off](#power-off) | `[car]`, `[code 0001f674, 0001c04c]` |
| `04` | Factory test request | Test number, length, data. See [Factory tests](#factory-tests). Not observed | `[code 000fcbfc]` |
| `20` | Mute request | `00` restore audio, other values mute. `00` is sent when the engine starts | `[car]` |
| `23` | Audio source changed | 1 byte | `[code]` |
| `24` | Video source changed | 1 byte | `[code]` |
| `25` | Radio status | See [Radio](#radio). Not observed | `[code 0001f674]` |
| `26` | Parameter | Number, value and optionally maximum and default. See [Parameters](#parameters) | `[car]` |
| `27`–`49`, `4B` | Vehicle-specific data | See [Vehicle-specific data](#vehicle-specific-data) | `[code]` |
| `4A` | Touch panel | `01` the touch panel is taken over, `00` it is returned to `Manager.exe`. Not observed | `[code 0001f674, 0019e3f4, 0019e474]` |
| `81` | Ignition (ACC) | `02` when the key is turned off. See [Power off](#power-off). `05` and `06` have no effect. Other values resume the rear screens | `[car]` for `02`, `[code 0001f674, 0001c0b8]` |
| `84` | Steering wheel key | Key code, count. The count was always `00`, also while a key is held. See [Steering wheel keys](#steering-wheel-keys) | `[car]` |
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

None of these commands was observed on the tested unit. They likely require a CAN decoder `[hypothesis]`. The formats are described in [Vehicle data](vehicle-data.md).

| Command | Function | Command | Function |
|---|---|---|---|
| `27` | Outside temperature | `37`–`39` | Three lines of text of the factory display |
| `28` | Climate control state | `3A` | Factory audio sources |
| `29` | Doors | `3B` | Parking sensors |
| `2A` | Vehicle settings, by item | `3C` | Play a sound |
| `2B` | Tire pressure | `3E` | Telephone of the vehicle |
| `2C` | Seat belts and airbag | `40` | Factory amplifier |
| `2D` | Trip computer, by item | `41`, `42` | Consumption graphs |
| `2E` | Automatic parking | `43` | Trip computer |
| `2F` | Steering angle `[hypothesis]` | `44` | Vehicle identification number |
| `30` | Range and consumption | `45` | Climate control, by item |
| `31`, `32` | Trips A and B | `46` | Compass |
| `34` | Vehicle settings | `49` | Energy flow of hybrid vehicles |
| `36` | [Alerts](vehicle-alerts.md) | `4B` | Ford SYNC |

`3C` carries the number of the sound, the repetitions and the duration in units of 10 ms. All other commands are only written to the debug log.

### Steering wheel keys

Payload of command `84` `[car]`, `[code 0001cd18]`:

| Code | Key |
|---|---|
| `01` | Volume up |
| `02` | Volume down |
| `06` | Mode |
| `20` | Next |
| `21` | Previous |
| `40` | Next, held. Fast forward in `Manager.exe` |
| `41` | Previous, held. Rewind in `Manager.exe`. Not observed `[code]` |

A short press generates a single frame. While a key is held, the frame is repeated about every 110 ms, and no frame is sent when it is released `[car]`:

- Volume down repeats `02`.
- Next sends `40` instead of `20`, and repeats it.

Example, next track:

```
FF AA 84 02 20 00 A6
```

### Power off

The unit is turned off by the key or by the power button. The MCU repeats a frame and sends the plain text `STATUS_SLEEP\r\n` every 100 ms until power is cut `[car]`:

| Cause | Frame | Repetitions |
|---|---|---|
| Key | `FF AA 81 01 02 82` | 5 |
| Power button | `FF AA 02 01 02 01` | 10, in the only recording |

In most recordings, data was still being received 3.4 to 4 s after the first frame. Others ended earlier, after as little as 0.2 s, possibly because the last writes to the card were lost `[hypothesis]`. State should therefore be saved on the first frame. In both cases, the unit starts from the beginning when it is turned on again `[car]`.

The text is not framed, so the parser must resynchronize on `FF`. `DVD OPEN\r\n` was also received in this form, when the disc player was opened `[car]`.

When the key is turned off, `Manager.exe` responds with command `02`, payload `02`, once per second. Power is cut even without a response `[car]`.

### Handbrake

Only the value `01`, sent at startup, was observed. Operating the handbrake did not generate any frame `[car]`. The input may be permanently grounded on the tested installation `[hypothesis]`.

## Commands to the MCU

Names are taken from strings in `Manager.exe` `[code 000a9c84]`.

| Command | Name | Payload | Source |
|---|---|---|---|
| `01` | | Touch position `[hypothesis]`: horizontal and vertical (2 bytes each, big-endian), `01` pressed or `00` released. Specific models only | `[code 00097138]` |
| `02` | | `02`, sent during power off | `[car]` |
| `04` | | Reply to a factory test: test number, length, data. See [Factory tests](#factory-tests) | `[code 000ac240]` |
| `08` | `CMD_MEDIA_OPEN` | `01` DVD, `03` TV, `05` iPod, `20` music, `22` Bluetooth | `[car]` |
| `09` | `CMD_MEDIA_CONTROL` | `05` ejects the disc. `00 00 xx` closes a source: `01` DVD, `03` TV, `05` iPod, `08` radio, `20` music, `22` Bluetooth. Other actions are listed in [Source control](#source-control) | `[car]`, `[code 000ac5e0]` |
| `0A` | `CMD_MEDIA_INFO` | Information for external displays: type, 2 bytes, up to three texts and 2 optional bytes. See [Information for displays](#information-for-displays) | `[code 000aba08, 0002c4f8, 000f3da0, 000f4228]` |
| `0B` | `CMD_MEDIA_TITLE` | Text, in one of four encodings | `[code 000abc2c]` |
| `0C` | `CMD_MEDIA_TYPE` | Text of up to 8 characters | `[code 000ab85c]` |
| `11` | `CMD_BACK_LIGHT` | `00` off, `7F` on. Not observed: the tested unit controls the backlight through [GPIO](hardware.md#gpio) | `[code 000acf18]` |
| `15` | `CMD_AUDIO_PRE_VOL` | [Source](#volume-of-each-source), volume | `[code 000acd8c, 000898c4]` |
| `18` | `CMD_OSD` | Item, state. `00` is the mute indicator, `01` opens the menu drawn by the MCU on one model, and `02` was not identified | `[code 000acf7c, 000895a0, 00015a08]` |
| `19` | `CMD_OSD_BUTTON` | Number of the button. Meaning of `FF` not identified | `[code 000acf70, 0001f674]` |
| `1A` | `CMD_TOUCH_CLICK` | Horizontal and vertical position, from 0 to 255 across the screen, and the source on some models | `[code 000acfa4, 00026ab4]` |
| `20` | `CMD_MUTE` | `00` unmute, `01` mute. Not observed | `[code 000ad49c]` |
| `23` | `CMD_AUDIO_SWITCH` | `00` none, `01` Windows, `02` DVD, `03` radio, `05` phone, `07` TV, `0E` Bluetooth | `[car]` |
| `24` | `CMD_VIDEO_SWITCH` | `01` Windows, `04` TV, `06` rear camera. Not observed: `00` none, `02` DVD, `03` AV input. `05` and `07`–`0A` are also used, for unidentified sources | `[car]`, `[code 000ace1c]` |
| `25` | `CMD_RADIO` | See [Radio](#radio) | `[car]` |
| `26` | `CMD_PARAM` | Number, value. `0A 01` is sent when the DVD source opens. See [Parameters](#parameters) | `[car]`, `[code 000abd48]` |
| `2A` | `CMD_CAR_SET2` | [Vehicle settings](vehicle-data.md#settings), item and up to 15 bytes | `[code 001266e4]` |
| `2B` | | `04` or `05`. Requests [tire pressure](vehicle-data.md#tire-pressure) data | `[code 0013420c, 00139bf8]` |
| `33` | | Clears the [trip computer](vehicle-data.md#trip-computer) | `[code 000ab774]` |
| `34` | | [Vehicle settings](vehicle-data.md#settings), 6 bytes | `[code 0012660c]` |
| `35` | | Button of the [factory display](vehicle-data.md#factory-display-and-audio), `00` | `[code 000ad034]` |
| `3D` | `CMD_CAR_TEL` | [Telephone of the vehicle](vehicle-data.md#telephone-of-the-vehicle): action, length, number | `[code 000abe90, 001359a8]` |
| `45` | `CMD_CLIMATE2` | [Climate control](vehicle-data.md#climate-control): item and value, or 6 bytes for the departure times | `[code 000ab708, 00123d44]` |
| `46` | | `00` and the GPS heading (2 bytes), or `01` and `03` for the compass calibration | `[code 0012982c, 00135f4c]` |
| `47` | `CMD_NAVI` | [Next turn](vehicle-data.md#navigation): type, distance, unit and roundabout details | `[code 0002755c]` |
| `4B` | | [Ford SYNC](vehicle-data.md#ford-sync): `81 01` and a state, or `C6 02 A1` and a button | `[code 0012ff2c, 0012ff34, 0012fdb0]` |
| `50` | | `5C`, requests the firmware version | `[car]`, `[code 0001f458]` |
| `93` | `CMD_DATE_TIME` | Local time: year (2 bytes, big-endian), month, day, hour, minute, second. Sent as type `BB`. Not observed | `[code 000abf2c, 000f7180]` |
| `95` | `CMD_LED_COLOR` | Color of the button lights, 3 bytes from the least significant, followed by one byte not initialized by `Manager.exe` | `[code 000ab7e8]` |

These are all the commands sent by `Manager.exe` 2.99.0, from a search for every call to the functions that build frames `[code]`. Some are only sent on specific models.

On the tested unit, volume is controlled through I2C and not through the MCU.

### Radio

`CMD_RADIO` payloads are 4 bytes long:

| Payload | Function | Source |
|---|---|---|
| `01 ll oo pp` | Options. `ll` is the setting named *local* in `Manager.exe` (`03` observed), `oo` the bits below and `pp` the program type, from 0 to 31 | `[car]`, `[code 000ab4bc, 0011051c]` |
| `02 mm xx xx` | Seek: `01` up, `02` down, `03` automatic scan. `00` is accepted by the function but not used. The last 2 bytes are not initialized by `Manager.exe`. Not observed | `[code 000ab550, 00110da8, 00110df0]` |
| `03 hh ll xx` | Tune. The frequency is a 16-bit big-endian value, in units of 10 kHz for FM and 1 kHz for AM. `22 2E` is 87.5 MHz. The last byte is not initialized by `Manager.exe` | `[car]` for FM, `[code 000ab5f4]` |

| Bit of `oo` | Option |
|---|---|
| 7 | Always set |
| 6 | Traffic announcements (TA) |
| 5 | Alternative frequencies (AF) |
| 4 | Regional programs (REG) |
| 3 | Not identified. The log mentions *eon* and *pty* |

Status received in command `25` `[code 0001f674]`:

| Payload | Function |
|---|---|
| `02` | Seek finished |
| `03 hh ll xx` | Current frequency, in the same units, and a value passed to the radio screen |
| `05 xx` | Traffic announcement, in bit 7: `1` started, `0` ended |

### Source control

First byte of command `09`, followed by `00` and the source `[code 000ac5e0, 000ab400]`. The names are those of the buttons in `Manager.exe`. Only `00` and `05` were observed `[car]`.

| Action | Function | Action | Function |
|---|---|---|---|
| `00` | Close | `12` | DVD setup |
| `01` | Play | `13` | Repeat |
| `02` | Pause | `14` | DVD display, TV standard |
| `03` | Next | `15` | Next disc |
| `04` | Previous | `16` | Previous disc |
| `05` | Eject | `17` | Play or pause |
| `06` | DVD title | `18` | TV scan |
| `07` | DVD subtitle | `1A` | Volume up |
| `08` | DVD or TV audio | `1B` | Volume down |
| `0F` | Fast forward | `1C` | Radio band |
| `10` | Rewind | `1F` | Stop |
| `11` | DVD menu | `20`, `21` | USB list, shuffle |

`09` to `0D`, `19`, `1D` and `1E` are also used, without a name.

Sources `[code 000ab400, 000f11e4]`: `01` DVD, `02` disc changer, `03` TV, `04` auxiliary input, `05` iPod, `06` factory radio, `07` factory disc changer, `08` radio, `10` AV input, `20` music, `21` video, `22` Bluetooth. `09`, `23` and `25` are also used, for unidentified sources.

### Information for displays

Types of command `0A` `[code 000aba08, 0002c4f8, 000f3da0, 000f4228]`:

| Type | Content |
|---|---|
| `02` | Phone status: two levels, with the value in the high nibble and the maximum, `5`, in the low nibble, and a text |
| `03` | Call: state from `1` to `3`, number and name |
| `04` | Device status: `02` and `01` if a device is present |
| `05` | Position in the playlist: current item (2 bytes), and total (2 bytes) in the optional bytes |
| `10` | Track, with up to three texts. Meaning of the 2 bytes not identified |

Repeated information is not sent.

### Volume of each source

Source numbers of command `15`, which differ from those of the other commands `[code 000898c4]`:

| Number | Source | Number | Source |
|---|---|---|---|
| `01` | Not named | `08` | Auxiliary input |
| `02` | DVD | `0D` | Navigation |
| `03` | Radio | `0E` | Bluetooth music |
| `04` | iPod | `0F` | Not named |
| `05` | Bluetooth | `11` | Digital radio |
| `06` | AV input | `12` | Chime |
| `07` | TV | `13` | iPod, second entry |

### Parameters

Command `26` in both directions. *S* is sent by `Manager.exe` and *R* is received `[code 000abd48, 0001f674, 00079acc]`. On the tested unit, only `0A` was sent and only `50` was received `[car]`.

| Number | Direction | Function |
|---|---|---|
| `00` | S, R | Volume |
| `01`, `02`, `03` | S, R | Bass, middle, treble |
| `04`, `05` | S, R | Fader (front and rear), balance (left and right) `[code 000ae0f4, 000b4480]` |
| `06` | S, R | Gain, option `A003` |
| `07` | S, R | Level relative to a reference, in dB |
| `0A` | S | `01` when the DVD source opens |
| `10` | R | Rear camera on (`01`) or off (`00`) |
| `11` | R | On or off, stored with the video settings. Function not identified |
| `1F` | R | Mute state and a second value, for the volume indicator |
| `20` | R | Temperature unit: `00` °C, `01` °F |
| `21` | S, R | Language |
| `22` | S, R | Clock: `00` 24 hours, `01` 12 hours |
| `23` | S, R | Date format |
| `24` | S, R | Service mode: `01` on, `00` off |
| `25` | S, R | [Units](vehicle-data.md#units) |
| `26` | S, R | Volume of the key tone |
| `27` | S | Not identified |
| `28` | S, R | Bluetooth volume |
| `29` | S, R | Fourth tone adjustment |
| `2F` | S, R | Chime volume |
| `31` | S, R | Pause the media while the rear camera is shown |
| `32` | S, R | Sound of the parking sensors |
| `33` | S | Function of the programmable key |
| `40` | S | Equalizer preset |
| `41` and above | S | Equalizer bands |
| `50` | R | `00` hides the *Wheel* tab of the settings screen, used to learn the steering wheel keys. Other values show it. The tested unit sends `50 00` at startup `[car]`, `[code 00079acc, 00075b5c]` |
| `51` | S | Bit 0: use the Bluetooth of the vehicle. Bit 1: use the camera of the vehicle |

- For `00` to `07`, `26`, `28`, `29` and `2F`, the received value is the maximum, followed by the default. `FF` as default selects half of the maximum `[code 00079acc]`.
- Languages: `0` English, `1` Chinese (simplified), `2` French, `3` Chinese (traditional), `4` Spanish, `5` Russian, `6` German, `7` Dutch, `8` Italian, `9` Turkish `[code 0001f674, 0010c28c]`. `9` is only sent.

### Factory tests

Received command `04` runs a test and answers with the same number, a length and the result, `01` for success `[code 000fcbfc]`. The program identifies this function as *Roadrover Prima Test Service V1.0*. None was observed or tried on the tested unit.

| Test | Function |
|---|---|
| `1` | Returns the name and version of the test service |
| `4`, `5`, `12`, `15` | Sends an event to the window of the program. Effect not identified |
| `6` | Writes and reads `\Storage Card\TestTxt.txt` |
| `7` | Reads `A.txt`, `B.txt` and `C.txt` from up to three USB drives |
| `8` | Writes and reads `Info.txt` on up to three USB drives |
| `9`, `11` | Serial port test `[code 000fcb48]` |
| `13` | GPS state |
| `14` | Not identified |

Test numbers are decimal. `2`, `3` and `10` are reported as not supported.

## Open questions

- Effect of `11`, `20` and `93` on the tested unit
- Functions marked as not identified. See [Coverage](coverage.md)
