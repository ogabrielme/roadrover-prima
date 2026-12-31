# Bluetooth protocol

The Bluetooth module is a CSR BlueCore5 (`BC05`) that runs the Bluetooth stack, including HFP, PBAP, A2DP and AVRCP. Windows sends requests and receives events through a serial port.

Source tags (`[car]`, `[code]`, `[hypothesis]`) are defined in the [README](../README.md#conventions). Function addresses refer to `Manager.exe` 2.99.0. Message types, keys and payload values are hexadecimal unless noted.

`Manager.exe` supports two module variants, ROM and Flash, selected by a board signal `[code 001a3c8c]`. The message types below belong to the **Flash** variant, with module firmware `BCSM_DEV_R_2_4_0_100528_1645_001F_SP_BCSP_REL_CVC` `[car]`. All observations were made with iPhones.

## Transport

- `COM0:`, 115200 baud, 8 data bits, even parity, 1 stop bit, opened for exclusive access `[car]`, `[code 00065a3c, 00065f2c]`.
- Framing is BCSP (BlueCore Serial Protocol) with CRC. Unacknowledged frames are retransmitted after 250 ms `[code]`. [ubcsp](https://github.com/bluez/bluez/blob/4.99/tools/ubcsp.c) is an open source implementation by CSR.

| BCSP channel | Use |
|---|---|
| 1 | Link establishment |
| 2 | BCCMD: module configuration |
| 13 (decimal) | Application messages |

## Message format

Channel 13 `[car]`, `[code 000658d4]`. All fields are 16-bit little-endian words.

| Offset | Field |
|---|---|
| 0 | Total length in words, including this header |
| 2 | `0201` |
| 4 | Message type |
| 6 | Payload length in bytes |
| 8 | Payload |

Payload values are also 16-bit words, except where noted. *Device* is the pairing slot, 1 to 8. Text is sent as one word per character and padded with zeros to 32 characters.

Message types follow this scheme:

- Requests use `00xx` and `01xx`.
- The reply to a request uses its type plus `0200`. The first word is a [result code](#result-codes).
- Events use `04xx` and `05xx`.

Example, next track on device 1:

```
06 00 01 02 50 00 04 00 01 00 0C 00
```

## Requests

| Type | Function | Payload | Source |
|---|---|---|---|
| `0000` | Start | None | `[car]` |
| `0001` | Stop | None | `[code 00062b90]` |
| `0003` | Dial | Device, `0`, number | `[car]`, `[code 00065610]` |
| `0004` | End call | Device | `[car]` |
| `0005` | Answer call | Device | `[car]` |
| `0006` | Reject call | Device | `[car]` |
| `0007` | Send DTMF | Device, character | `[car]`, `[code 000656f4]` |
| `0008` | Transfer call audio | Device | `[car]`, `[code 00056e7c]` |
| `000C` | Volume | 2 words. `Manager.exe` sends `1`, `D` and `2`, `F` | `[code 00052c10]` |
| `000F` | Voice assistant | Device, `0` to open | `[car]`, `[code 00051560]` |
| `0027` | Download phone book | See [Phone book](#phone-book) | `[car]`, `[code 000514c8]` |
| `002A` | Cancel phone book download | Device | `[code 00054ef8]` |
| `0035` | Start audio stream | Device | `[code 00051460]` |
| `0036` | Close audio stream | Device | `[code 00051490]` |
| `0050` | Music control | Device, command. See [Music](#music) | `[car]` |
| `0051` | Track metadata | See [Track metadata](#track-metadata) | `[car]` |
| `0159` | Read paired device | Device | `[car]` |
| `015A` | Pair with a discovered device | 1 word | `[code 0005142c]` |
| `015B` | Delete paired device | Bit mask: `1 << (device - 1)` | `[code 000513f0]` |
| `015D` | Connect profile | Device, profile | `[car]` |
| `015E` | Disconnect profile | Device, profile | `[car]` |
| `015F` | Authorize profile | Device, profile, `1` accept or `0` reject | `[car]`, `[code 00052c38]` |
| `0161` | Start discovery | `8`, `0040`, `0`: maximum number of devices and class of device, telephony | `[code 000538f8]` |
| `0162` | Stop discovery | None | `[code 00062e54]` |
| `0163` | PIN reply | Device, `1`, length, PIN in 16 characters | `[code 00052a04]` |
| `0164` | Read module version | None. Answered by `055C` | `[car]` |

`Manager.exe` never sends `0051` to this module. It was found by probing message types on the head unit.

## Events

| Type | Event | Payload | Source |
|---|---|---|---|
| `0402` | Call volume set by the phone | Device, volume from `0` to `F`. See [Incoming calls](#incoming-calls). Ignored by `Manager.exe` | `[car]` |
| `0403` | Ring | Device. Repeated about every 3 s while the phone rings | `[car]` |
| `0404` | Call state | Device, [state](#calls) | `[car]` |
| `0405` | Caller number | Device, length in bytes, number in UTF-16. Follows each `0403` | `[car]`, `[code 000531d4]` |
| `0409` | Phone signal level | Device, level | `[car]` |
| `040B` | Phone battery level | Device, level | `[car]` |
| `040D` | Call list entry | Device, position in the list, direction (`0` incoming, `1` outgoing), state, `1` if part of a conference, 1 word not identified, number | `[code 0005323c]` |
| `040F` | Voice assistant state | `0` opened, `4` closed by the phone | `[car]` |
| `0410` | Call audio | Device, `0` opened or `1` closed | `[car]` |
| `0412` | Call ended by `0004` | Device, `0`. Not sent when the call is rejected or ended by the other side. Ignored by `Manager.exe` | `[car]` |
| `0426` | Phone book download started | Device, 3 words | `[car]` |
| `0427` | Phone book data | Device, length, bytes | `[car]` |
| `0428` | Phone book download finished | Device, `0` | `[car]` |
| `0435` | Audio stream started | Device | `[car]` |
| `0436` | Audio stream closed | Device | `[car]` |
| `0437` | Audio stream suspended | Device | `[car]` |
| `0450` | Control button from the phone | Device, command, with the values of `0050`. Only written to the debug log | `[code 000535bc, 0006474c]` |
| `0451` | Metadata started | Number of items | `[car]` |
| `0452` | Metadata data | Device, length, bytes | `[car]` |
| `0453` | Metadata finished | | `[car]` |
| `0454` | AVRCP notification | Device, event, `0` current or `1` changed, value in 8 bytes. See [Notifications](#notifications) | `[car]` |
| `0455` | Playback position | Device, duration (2 words), position (2 words), [playback state](#notifications) | `[car]` |
| `045E` | Reply of the phone to a control button | Device, result. See [Control buttons](#control-buttons) | `[car]` |
| `0459` | Audio stream format | Device, `0`, `0035`, sample rate, `3`, `4`, `0010`. `AC44` is 44,100 Hz. The other values match an SBC stream with a bitpool of 53, joint stereo and 16 blocks `[hypothesis]` | `[car]` |
| `0555` | Name of the device being paired | | `[car]` |
| `0556` | Pairing result | Device, `0` on success | `[car]` |
| `0557` | Profile state | Device, `0` connected, `2` failed or `3` disconnected, profile | `[car]` |
| `0558` | Profile authorization request | Device, profile. Answered with `015F` | `[car]` |
| `0559` | Discovery finished | | `[code]` |
| `055A` | PIN request | Device. Answered with `0163` | `[code]` |
| `055B` | Discovered device | Number, name | `[code 0005084c]` |
| `055C` | Module version | Part number, text | `[car]` |
| `055D` | Paired device changed | Device, name | `[car]` |

Durations and positions are in milliseconds, with the most significant word first.

The following events are received but ignored by `Manager.exe`, so their meaning is not confirmed. The first word is the device:

| Type | Values | Observations `[car]` | Possible meaning `[hypothesis]` |
|---|---|---|---|
| `040A` | `0` | After connecting HFP, together with `0409` and `040B` | Roaming, the HFP indicator between signal and battery |
| `0561` | `1` | While profiles are being connected. Not sent when the connection is lost | Authentication or encryption of the radio link |
| `0562` | `0`, `0180`, `0320` | `0180` after 4 to 30 s without other messages. `0` when a call arrives or music starts | Interval of the low-power mode, in units of 0.625 ms |

## ROM variant

The ROM variant uses other message types with the same functions. `Manager.exe` builds each request with the ROM type, and converts it for the Flash variant in `00050e48` `[code]`. This variant was not tested.

- The reply to a request uses its type plus `0100`.
- Events use `02xx`.

| Request | Flash | ROM | Request | Flash | ROM |
|---|---|---|---|---|---|
| Start | `0000` | `00` | Volume | `000C` | `16` |
| Stop | `0001` | `01` | Voice assistant | `000F` | `19` |
| Read paired device | `0159` | `06` | Download phone book | `0027` | `1C` |
| Pair | `015A` | `08` | Cancel phone book download | `002A` | `20` |
| Delete paired device | `015B` | `09` | Start audio stream | `0035` | `21` |
| Connect profile | `015D` | `0B` | Close audio stream | `0036` | `22` |
| Disconnect profile | `015E` | `0C` | Music control | `0050` | `23` |
| Dial | `0003` | `0D` | Authorize profile | `015F` | `24` |
| End call | `0004` | `0E` | Start discovery | `0161` | `26` |
| Answer call | `0005` | `0F` | Stop discovery | `0162` | `27` |
| Reject call | `0006` | `10` | PIN reply | `0163` | `28` |
| Send DTMF | `0007` | `11` | Read module version | `0164` | `29` |
| Transfer call audio | `0008` | `12` | | | |

Events with the same handler in both variants `[code 00050958, 000561b8]`:

| Flash | ROM | Flash | ROM | Flash | ROM |
|---|---|---|---|---|---|
| `0403` | `0204` | `0428` | `020E` | `0558` | `021B` |
| `0404` | `0205` | `0435` | `0216` | `0559` | `021C` |
| `0405` | `0206` | `0436` | `0217` | `055A` | `021D` |
| `040D` | `0224` | `0437` | `0219` | `055B` | `021E` |
| `0426` | `020C` | `0450` | `0218` | `055C` | `0226` |
| `0427` | `020D` | `0556` | `0201` | `055D` | `0208` |
| | | `0557` | `0203` | | |

## Result codes

`[code 000510a4]`

| Code | Name in `Manager.exe` | Code | Name in `Manager.exe` |
|---|---|---|---|
| `00` | success | `0E` | slc not estab. |
| `01` | initiated | `0F` | slc not avail. |
| `02` | redundant | `10` | slc auth. timeout |
| `03` | spk volume at max | `11` | no more profile conns |
| `04` | spk volume at min | `12` | call not active |
| `05` | mic gain at max | `13` | device busy |
| `06` | mic gain at min | `14` | invalid call action |
| `07` | not active | `15` | func. not supp. |
| `08` | profile not init | `16` | already paired |
| `09` | profile not ready | `17` | device not paired |
| `0A` | invalid param | `18` | ps-store write fail |
| `0B` | invalid msg id | `19` | request failed |
| `0C` | invalid device id | `1A` | not supported |
| `0D` | invalid profile | `1B` | licence not found |

*SLC* is the service level connection. In practice, `0E` is returned when the profile is not connected `[car]`.

## Startup

1. Establish the BCSP link.
2. Send the [module configuration](#module-configuration) on channel 2. The last command restarts the module.
3. Establish the BCSP link again. Steps 1 to 3 take about 4 s `[car]`.
4. Send `0000` (start), `0164` (version) and `0159` for devices 1 to 8. Empty slots return `17`.
5. Connect the profiles with `015D`.

`Manager.exe` waits about 700 ms before step 4. A delay of 100 ms was also sufficient `[car]`.

The module keeps its connections when no program is using the serial port: music continues to play after `Manager.exe` is closed. It stops when a program establishes the link again `[car]`.

## Module configuration

Channel 2 carries BCCMD messages, the standard CSR configuration protocol, also implemented by `bccmd` in BlueZ. All fields are 16-bit little-endian words.

| Word | Field |
|---|---|
| 0 | Type: `0` read, `2` write |
| 1 | Total length in words |
| 2 | Sequence number |
| 3 | Command |
| 4 | Status, `0` in requests |
| 5... | Payload |

`Manager.exe` sends command `7003` once per setting, followed by `6000` and `4002`. The last one restarts the module `[car]`. The payload of `7003` is the key, the value length in words, `0` and the value.

> [!CAUTION]
> These settings include the clock frequency and baud rate of the module. Incorrect values can make it unreachable. Do not change settings with unknown meaning.

| Key | Meaning |
|---|---|
| `0001` | Bluetooth address of the head unit, 4 words. Phones use it to recognize the head unit |
| `01BE` | UART baud rate. `01D8` is 115200 |
| `01FE` | Crystal frequency in kHz. `6590` is 26 MHz |
| `02A0` | Device name (32 characters), PIN (16 characters) and class of device `0024 0408` (car audio) |

On first use, `Manager.exe` generates a random address and stores it in `\NAND Flash\Profile\BC05_HISTORY.dat` `[code 000517c4, 00050664]`. The device name is read from `bt_name` in `CONFIG.INI`. The default PIN is `1234`.

<details>
<summary>All settings sent by <code>Manager.exe</code>, in order</summary>

The address, sent first, is omitted.

| Key | Value |
|---|---|
| `01FE` | `6590` |
| `01BE` | `01D8` |
| `03CC` | `0001` |
| `041F` | `001F` |
| `0420` | `001F` |
| `0421` | `0000` |
| `0422` | `0000` |
| `00EF` | `FFFF 7E8F 1998 8000` |
| `01B9` | `0004` |
| `00F2` | `0001` |
| `01AB` | `0001` |
| `01B0` | `0001` |
| `0202` | `0000` |
| `0229` | `0001` |
| `023B` | `0000` |
| `0246` | `0000` |
| `0192` | `0001 0000 00FA` |
| `024D` | `0000` |
| `03CC` | `0001` |
| `01F9` | `0001` |
| `029B` | `F000` |
| `000D` | `0002` |
| `000E` | `0001` |
| `01B8` | `000C` |
| `01DB` | `0010` |
| `01E8` | `000E` |
| `01D9` | `0406` |
| `02A0` | Name, PIN and class of device |
| `028F` | `45F0` |
| `0293` | `000E 000E` |
| `2288` | `95C4 4709 D909 1221` |
| `2280` | `2280 0000 0080 8060 003F C180 FFFF 0000 0006 000E 5F00 FFFF 5743 0000 5743 C000 EEE6 FF96 FFCA 0000 0000 0000 0000 00C1 3100 EB84 0006 7E00 88E7` |

</details>

### Diagnostics

Commands `6805` (panic) and `6806` (fault) return the reason of the last unexpected restart when sent with type `0`. After the restarts described in [Known issues](#known-issues), `6805` returned `44`. In one case, it still returned `44` after a later restart with `4002`. On other startups, it returned `2E` or varying values `[car]`.

## Connection

| Profile | Function |
|---|---|
| `1` | HFP, calls |
| `2` | PBAP, phone book |
| `4` | A2DP, audio |
| `8` | AVRCP, music control |

- Connect HFP first. A2DP and AVRCP can then be requested together `[car]`.
- `0557` reports the outcome of each request. Shortly after startup, requests can fail within 0.4 to 0.7 s. Retrying after 0.5 s is sufficient `[car]`.
- Only one HFP connection attempt can be active. A second `015D` returns `11` `[car]`.
- When the phone does not respond, the attempt fails after 5 to 29 s `[car]`.
- When requested as soon as HFP connects, AVRCP usually connects in 0.4 to 1 s. In one of 12 connections, it took 30 s, after the unit had been off for about 10 s `[car]`.
- `Manager.exe` disconnects profiles in the order A2DP, PBAP, HFP `[code 00054e24]`.
- Before deleting a connected device, `Manager.exe` disconnects it and waits 1 s `[code 00053780]`.

### Pairing

Pairing can be started from the phone without any request from the head unit. The observed sequence was `0555`, `0556`, `0561` and, about 2 s after the first event, `055D`. The phone accepted the PIN stored in the module configuration, and `055A` was not received `[car]`. The module does not connect to the new device automatically.

## Music

### Control buttons

Commands for `0050`, also used in `0450`. Each button has a press and a release code `[code 0006474c]`. The press codes of play, pause, next and previous were used on the tested unit, without sending the release `[car]`.

| Press | Release | Button | Press | Release | Button |
|---|---|---|---|---|---|
| `00` | `01` | Volume up | `0C` | `0D` | Next |
| `02` | `03` | Volume down | `0E` | `0F` | Previous |
| `04` | `05` | Mute | `10` | | Next group |
| `06` | `07` | Play | `11` | | Previous group |
| `08` | `09` | Stop | `12` | `13` | Fast forward |
| `0A` | `0B` | Pause | `14` | `15` | Rewind |

The phone answers each command with `045E` `[car]`. In about 300 commands, the result was `1` in most cases, after 0.17 s (median), and `2` in 38 cases, after 0.05 s. The command took effect with both. `0` was received twice, 1.5 s and 2 s after the command.

### Notifications

AVRCP notifications (`0454`) `[car]`:

| Event | Value |
|---|---|
| `1` | Playback state, in the first word: `0` stopped, `1` playing, `2` paused |
| `2` | Track identifier. Zeros in most cases, `FFFFFFFFFFFFFFFF` when no track is selected |

- No other event was received `[car]`.
- Notifications only start after a request is sent to AVRCP (`0050` or `0051`). `0051` was reliable; `0050` was not when sent immediately after connecting `[car]`.
- `0435` does not imply that music is playing: the stream can open while the phone is paused. Use event `1` instead `[car]`.
- Phones confirmed play in 0.15 to 0.3 s and pause in 0.6 to 0.7 s `[car]`.
- After an event with `1` (changed), the next change is only reported once the same event is received with `0` (current). Changes in this interval are not reported. For event `2`, the interval was 1.1 s (median of 323), up to 3.2 s in 90% of cases and 7.1 s at most `[car]`.

### Track metadata

Request `0051` `[car]`:

| Payload | Result |
|---|---|
| Device and seven zeros | All available attributes |
| Device, count, attribute identifiers, padded to 8 words | Selected attributes. Only the first two are returned |

The response is `0251`, `0451`, one or more `0452` and `0453`, followed by `0455`. If no track is available, the attributes have length 0 and `0455` contains zeros `[car]`.

The data in `0452` is split into chunks of up to 112 bytes. After reassembly, each attribute has the following format, in big-endian order as defined by AVRCP:

| Size | Field |
|---|---|
| 4 | Attribute: `1` title, `2` artist, `3` album, `4` track number, `5` number of tracks, `6` genre, `7` duration in ms |
| 2 | Character set: `6A`, UTF-8 |
| 2 | Length |
| *n* | Text |

- Shortly after a track change, the phone can still return the previous title. This occurred in 7 of 11 requests sent within 12 ms and in none sent after 1.3 s `[car]`.
- `0455` is only valid at the time it is received. Seeking on the phone does not generate an event `[car]`.
- Attributes `5` and `6` had length 0 in all 36 replies that included them `[car]`.
- Attribute `8`, the cover art handle of AVRCP 1.6, is not included in the reply to a request for all attributes `[car]`.

#### Empty replies

Some requests are answered only by `0251` and `0453`, without `0452`. The result depends on the state of the module when the request is sent. The table does not include 47 requests sent before the first notifications, 6 of them with empty replies `[car]`:

| State | Requests | Empty replies |
|---|---|---|
| Events `1` and `2` last received with `0` | 3,252 | 2 |
| Event `1` or `2` received with `1` less than 0.9 s before, and not yet with `0` | 316 | 5 |
| Same, after 0.9 s | 193 | 48 |
| Overlapping with another `0051` | 204 | 40 |

- In 95 of all 101 empty replies, `0453` arrived within 0.1 s of `0251`. The module likely handles one AVRCP operation at a time, and requesting the next notification from the phone is one of them `[hypothesis]`.
- In the other 6, `0453` arrived after about 4 s, likely a timeout `[hypothesis]`.
- Empty replies count towards a [restart of the module](#known-issues). To avoid them, wait for `0453` before the next request and, after an event with `1`, for the same event with `0`.

## Calls

Call state, used in `0404` and `040D` `[code 00064674]`:

| State | Meaning | State | Meaning |
|---|---|---|---|
| `0` | No call | `5` | Call waiting |
| `1` | Incoming | `6` | Conference |
| `2` | Dialing | `7` | On hold |
| `3` | Ringing at the remote end | `8` | Calls swapped |
| `4` | Active | | |

- After `0003`, the first `0404` arrived in 0.4 to 1.3 s. `0004` sent before that event is accepted, but the call continues `[car]`.
- Music is suspended by the phone during calls (`0437`) and resumes automatically (`0435`) `[car]`.
- `000F` with `0` opens the voice assistant of the phone. With `1`, it returned `19` `[car]`.
- Some voice applications appear as outgoing calls. For these, `0004` did not end the session, and `0008` moved the audio to the phone with no way to bring it back `[car]`.

### Incoming calls

Sequence observed with an iPhone `[car]`:

1. `0404` with `1`, in some cases `0402` with `1` and, 0.3 to 0.6 s later, `0410` with `0`. The audio channel opens before the call is answered.
2. About 3 s after the first event, `0403` and `0405`, repeated about every 3 s. The number was received with and without the country code.
3. The next events depend on the action:

| Action | Events |
|---|---|
| Answer, `0005` | `0205`, `0404` with `4` after 0.1 s, `0402` with the call volume |
| End the answered call, `0004` | `0204`, `0412`, `0410` with `1`. No `0404` with `0` was received |
| Reject, `0006` | `0206`, `0404` with `0`, `0410` with `1` |
| The caller gives up | `0404` with `0`, `0410` with `1` |

- During the call, the volume buttons of the phone generate `0402`, one step at a time. After `0435`, when music starts, `0402` was always `E`.
- `0008` moved the audio to the phone (`0410` with `1`) and, sent again, back to the vehicle (`0410` with `0`). The call state did not change.
- The [result](#result-codes) was `0` for `0007` and `0008`, and `1` for `0004`, `0005` and `0006`.

## Phone book

Request `0027`, 10 words `[car]`, `[code 000514c8]`:

| Word | Field |
|---|---|
| 0 | Device |
| 1 | Storage: `1` phone, `2` SIM card |
| 2 | List: `1` contacts, `2` received calls, `3` dialed calls, `4` missed calls |
| 3 | First entry. In contacts, entry `0` is the owner of the phone |
| 4 | Maximum number of entries |
| 5 | `1`, likely the vCard 3.0 format `[hypothesis]` |
| 6 | `0` |
| 7 | `87`, likely the PBAP field filter: version, name and phone number `[hypothesis]` |
| 8–9 | `0` |

`Manager.exe` requests 2,000 contacts and 10 calls from each list.

The response is `0227`, `0426`, several `0427` and `0428`. The reassembled data is a sequence of vCards. Call entries include `X-IRMC-CALL-DATETIME` with the type `MISSED`, `RECEIVED` or `DIALED`. Downloading 389 contact numbers took 46 s `[car]`.

`Manager.exe` waits 5 s after connecting PBAP and 0.5 s between lists. If a download stalls for 20 s, it sends `002A` `[code 00054ef8]`.

## Known issues

**The module restarts after 9 or 10 metadata replies of two types** `[car]`:

- [Empty replies](#empty-replies)
- Replies to requests for all attributes

The two types are counted together, regardless of the time between them. The restart happens on the next `0051`, which receives no reply, and the phone reconnects after about 12 s. All 10 observed restarts followed this pattern.

- Other replies are not counted. 2,000 requests for selected attributes, sent one at a time in less than 7 min, had one empty reply and did not cause a restart. In 1,922 of them, events `1` and `2` were last received with `0`. The other 78 were sent 0.2 to 0.8 s after an event with `1`.
- Only a restart of the module clears the count. `0053` and reconnecting AVRCP do not.
- The cause may be memory that the module does not release after these replies `[hypothesis]`.

To avoid the restart, request selected attributes only, and prevent empty replies.

**`0052` restarts the module** when sent with only the device as payload `[car]`. Do not use it.

**Disconnecting A2DP can restart the module.** `Manager.exe` does this when leaving the Bluetooth source, and the module restarted 1.6 s later in all three observations `[car]`. Pausing without disconnecting avoids the problem.

## Open questions

- Meaning of the events ignored by `Manager.exe`
- Function of `0053`, which returns success without a visible effect
- Meaning of the first word of `000C`
- Remaining words of `0159` replies and `0426`
- Payloads of the ROM variant, which were not compared
