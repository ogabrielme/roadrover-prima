# Coverage

Status of the reverse engineering for each command, message, chip and interface. It shows what can be relied on and what is still open.

Source tags (`[car]`, `[code]`, `[hypothesis]`) are defined in the [README](../README.md#conventions). Commands, message types and addresses are hexadecimal.

| Status | Meaning |
|---|---|
| Confirmed | Observed on the tested unit, with known function |
| Code | Function and format read in `Manager.exe`. Not observed |
| Partial | Function known or likely, format incomplete |
| Unknown | Exists, but its function was not identified |

The lists of commands and messages come from a search of the whole `Manager.exe` 2.99.0, including the functions only referenced by pointers `[code]`, and from every recording made on the tested unit `[car]`. Commands that only exist in the firmware of the MCU or of the Bluetooth module are not included.

## Summary

| | Confirmed | Code | Partial | Unknown | Total |
|---|---|---|---|---|---|
| [Commands from the MCU](#commands-from-the-mcu) | 6 | 12 | 28 | 2 | 48 |
| [Commands to the MCU](#commands-to-the-mcu) | 5 | 8 | 18 | 0 | 31 |
| [Bluetooth requests](#bluetooth-requests) | 13 | 12 | 1 | 2 | 28 |
| [Bluetooth events](#bluetooth-events) | 22 | 5 | 8 | 1 | 36 |
| **Total** | 46 | 37 | 55 | 5 | 143 |

## Commands from the MCU

Details in [MCU protocol](mcu-protocol.md#commands-from-the-mcu).

| Command | Function | Status | Missing |
|---|---|---|---|
| `02` | Power | Partial | When it is sent, and its values |
| `04` | Factory test request | Partial | Tests 1 to 15 |
| `20` | Mute request | Confirmed | Values other than `00` were not observed |
| `23` | Audio source changed | Code | |
| `24` | Video source changed | Code | |
| `25` | Radio status | Partial | Meaning of the 4 bytes |
| `26` | Parameter | Partial | Only parameter `50` was observed. Meaning of most numbers |
| `27` | Outside temperature | Code | |
| `28` | Climate control | Partial | Meaning of each bit |
| `29` | Doors | Partial | Position of each bit |
| `2A` | Vehicle settings, second format | Partial | Meaning of each item |
| `2B` | Tire pressure | Partial | Format |
| `2C` | | Unknown | 2 bytes |
| `2D` | Trip computer, by item | Partial | Units |
| `2E` | | Unknown | 1 byte |
| `2F` | Steering angle `[hypothesis]` | Partial | Function and unit |
| `30` | Range, refueling and consumption | Partial | Units |
| `31`, `32` | Trips A and B | Partial | Units |
| `34` | Vehicle settings | Partial | Meaning of each bit |
| `36` | Vehicle alerts | Partial | List of alerts |
| `37`–`39` | Text of the factory display | Code | |
| `3A` | State of the factory audio sources | Partial | Format of each source |
| `3B` | Parking sensors | Partial | Position of each sensor |
| `3C` | Play a sound | Code | |
| `3E` | Telephone of the vehicle | Partial | List of states |
| `40` | Factory amplifier | Partial | Meaning of each byte |
| `41`, `42` | Consumption | Partial | Units |
| `43` | Trip computer | Partial | Units |
| `44` | Text, 18 characters | Partial | Function |
| `45` | Climate control, second format | Partial | Format |
| `46` | Compass | Code | |
| `49` | Energy flow of hybrid vehicles | Partial | Meaning of each byte |
| `4A` | Hook state | Partial | Values |
| `4B` | Ford SYNC | Partial | Messages |
| `81` | Ignition | Confirmed | Values other than `02` |
| `84` | Steering wheel key | Confirmed | Long press |
| `85` | Analog input | Code | |
| `8A` | Disc player status | Code | |
| `90` | Handbrake | Partial | Only the value `01` was observed |
| `91` | Reverse gear | Confirmed | |
| `92` | Panel illumination | Confirmed | |
| `93` | Date and time | Code | |
| `94` | RDS data | Code | |
| `A8` | Firmware version | Confirmed | |

## Commands to the MCU

Details in [MCU protocol](mcu-protocol.md#commands-to-the-mcu).

| Command | Function | Status | Missing |
|---|---|---|---|
| `01` | Touch position `[hypothesis]` | Partial | Function and unit |
| `02` | Power off | Confirmed | Values other than `02` |
| `04` | Factory test reply | Partial | Data of each test |
| `08` | Open a source | Confirmed | |
| `09` | Control a source | Partial | Other actions, `05` to `22` |
| `0A` | Track information | Partial | Values of the first 3 bytes |
| `0B` | Track title | Code | |
| `0C` | Track type | Code | |
| `11` | Backlight | Code | |
| `15` | Volume of a source | Partial | List of sources |
| `18` | On-screen indicators | Partial | List of items |
| `19` | On-screen buttons | Partial | List of buttons |
| `1A` | Touch position | Code | |
| `20` | Mute | Code | |
| `23` | Audio source | Confirmed | Remaining values |
| `24` | Video source | Confirmed | Values `05` and `07`–`0A` |
| `25` | Radio | Partial | `02` and the meaning of the option bits |
| `26` | Parameter | Partial | Meaning of most numbers |
| `2A` | Vehicle settings, second format | Partial | Meaning of each item |
| `2B` | Request tire pressure | Partial | Difference between `04` and `05` |
| `33` | Trip computer `[hypothesis]` | Partial | Function |
| `34` | Vehicle settings | Partial | Meaning of each bit |
| `35` | Button of the factory display | Partial | List of buttons |
| `3D` | Telephone of the vehicle | Partial | List of actions |
| `45` | Climate control | Partial | List of items |
| `46` | GPS heading and compass calibration | Code | |
| `47` | Next turn of the navigation | Partial | List of turns |
| `4B` | Ford SYNC | Partial | List of buttons |
| `50` | Request the firmware version | Confirmed | Payloads other than `5C` |
| `93` | Date and time | Code | |
| `95` | Color of the button lights | Code | |

## Bluetooth requests

Details in [Bluetooth protocol](bluetooth-protocol.md#requests). *Name* is the text used by `Manager.exe` in its log, with the prefix `BSM_` or `BCSM_` and the suffix `_REQ` removed. Types refer to the Flash variant. See [ROM variant](bluetooth-protocol.md#rom-variant).

| Type | Name | Status | Missing |
|---|---|---|---|
| `0000` | `STARTUP` | Confirmed | |
| `0001` | `SHUTDOWN` | Code | |
| `0003` | `OUTGOING_CALL` | Confirmed | |
| `0004` | `TERMINATE_CALL` | Confirmed | |
| `0005` | `ACCEPT_INCOMING_CALL` | Code | |
| `0006` | `REJECT_INCOMING_CALL` | Code | |
| `0007` | `SEND_DTMF` | Code | |
| `0008` | `TOGGLE_AUDIO` | Confirmed | |
| `000C` | `SET_VOLUME` | Partial | Meaning of the first word |
| `000F` | `HFP_VOICE_RECOGNITION_CONTROL` | Confirmed | |
| `0027` | `PB_DOWNLOAD_PHONEBOOK` | Confirmed | Words 5 and 7 |
| `002A` | `ABORT_PB_ACTION` | Code | |
| `0035` | `AV_STREAM_START` | Code | |
| `0036` | `AV_STREAM_CLOSE` | Code | |
| `0050` | `STREAM_CONTROL` | Confirmed | Other commands |
| `0051` | Not in `Manager.exe` | Confirmed | |
| `0052` | Not in `Manager.exe` | Unknown | Restarts the module |
| `0053` | Not in `Manager.exe` | Unknown | Returns success without a visible effect |
| `0159` | `GET_DEVICE_INFO` | Confirmed | Remaining words of the reply |
| `015A` | `GEN_PAIR_INQ_DEVICE` | Code | |
| `015B` | `GEN_UNPAIR_DEVICE` | Code | |
| `015D` | `ESTABLISH_SLC` | Confirmed | |
| `015E` | `DISCONNECT_SLC` | Confirmed | |
| `015F` | `AUTHORISE_SLC` | Confirmed | |
| `0161` | `START_DEVICE_INQUIRY` | Code | |
| `0162` | `STOP_DEVICE_INQUIRY` | Code | |
| `0163` | `AUTHENTICATE_DEVICE` | Code | |
| `0164` | `RETRIEVE_SWVER` | Confirmed | |

## Bluetooth events

Details in [Bluetooth protocol](bluetooth-protocol.md#events).

| Type | Event | Status | Missing |
|---|---|---|---|
| `0402` | Volume set by the phone `[hypothesis]` | Partial | Confirmation |
| `0403` | Incoming call | Code | |
| `0404` | Call state | Confirmed | |
| `0405` | Caller number | Code | |
| `0409` | Phone signal level | Confirmed | |
| `040A` | Roaming `[hypothesis]` | Partial | Confirmation |
| `040B` | Phone battery level | Confirmed | |
| `040D` | Call list entry | Partial | Position of each field |
| `040F` | Voice assistant state | Confirmed | |
| `0410` | Call audio | Confirmed | |
| `0412` | End of call `[hypothesis]` | Partial | Confirmation |
| `0426` | Phone book download started | Confirmed | 3 words |
| `0427` | Phone book data | Confirmed | |
| `0428` | Phone book download finished | Confirmed | |
| `0435`–`0437` | Audio stream started, closed and suspended | Confirmed | |
| `0450` | Control button from the phone | Partial | Payload |
| `0451`–`0453` | Track metadata | Confirmed | |
| `0454` | AVRCP notification | Confirmed | 3 words |
| `0455` | Playback position | Confirmed | |
| `0459` | Audio stream format | Partial | Words other than the sample rate |
| `045E` | | Unknown | |
| `0555` | Name of the device being paired | Confirmed | |
| `0556` | Pairing result | Confirmed | |
| `0557` | Profile state | Confirmed | |
| `0558` | Profile authorization request | Confirmed | |
| `0559` | Discovery finished | Code | |
| `055A` | PIN request | Code | |
| `055B` | Discovered device | Code | |
| `055C` | Module version | Confirmed | |
| `055D` | Paired device changed | Confirmed | |
| `0561` | State of the radio link `[hypothesis]` | Partial | Confirmation |
| `0562` | Interval of the low-power mode `[hypothesis]` | Partial | Confirmation |

## Chips

| Bus | Address | Chip | Status | Missing |
|---|---|---|---|---|
| `I2C1:` | `10` | AKM, input selector | Partial | Model. Registers other than `03` |
| `I2C1:` | `1C` | SAF7741, audio DSP and radio | Partial | [Radio tuning and reception](audio.md#open-questions) |
| `I2C1:` | `45` | TW88, video | Partial | Exact model. Registers of the on-screen text and panel timings |
| `I2C1:` | `6C` | TDA7801, amplifier | Partial | Registers other than `00` and `01` |
| `I2C2:` | `1A` | Audio converter | Partial | Model. Meaning of each register |
| `I2C2:` | `10`, `11` | Apple authentication coprocessor | Code | No response on the tested unit |
| `I2C1:` | `34`, `44`, `46` | TAS3204, TDA7419 and TDA7415 | Partial | Registers. Other models |
| `I2C1:` | `61` | Radio tuner | Partial | Model and registers. Other models |
| `I2C1:` | `48` | `R2S`, input selector used when the AKM is absent | Partial | Model and registers. Other models |
| `I2C1:` | `52` | | Unknown | 8-byte block at register `80`. Other models |
| `I2C2:` | `1F` | Audio codec, used for navigation | Partial | Model. Register `0C` only |
| | | MCU | Unknown | Model and firmware. No backup |

## Interfaces

| Interface | Status | Missing |
|---|---|---|
| `COM0:` transport (BCSP) | Confirmed | |
| Bluetooth module configuration | Partial | Meaning of most settings |
| Bluetooth ROM variant | Code | Payloads |
| Other Bluetooth modules, `ABT03H` and `ABT05H` | Unknown | Protocols. Other models |
| `COM2:` frames | Confirmed | |
| `COM3:` iPod | Unknown | Protocol not analyzed |
| `COM8:` GPS | Confirmed | |
| Optional serial ports | Partial | [Protocols of the devices](hardware.md#serial-ports) |
| I2C and GPIO drivers | Confirmed | |
| GPIO 0,7, 2,5 and 2,8 | Confirmed | |
| GPIO 0,6, 2,0, 2,4, 2,6, 2,7, 2,17 and 2,18 | Partial | [Function of some pins](hardware.md#gpio) |
| Panel buttons | Confirmed | Power button |
| Settings file `Audio.ini` | Partial | Function of some options |
| DVD player and TV receiver | Unknown | Not analyzed |

## Next steps

1. Complete the items marked as partial that only depend on the code.
2. Analyze the firmware of the MCU of other models, listed in the [firmware archive index](firmware-archive.md).
3. Test on the head unit only what remains open, one item at a time, with commands that `Manager.exe` sends on the same model.
