# Vehicle data

Format of the vehicle-specific commands exchanged with the MCU: climate control, doors, trip computer, tires, parking sensors, settings, telephone and Ford SYNC. The general commands and the frame format are described in [MCU protocol](mcu-protocol.md).

Source tags (`[car]`, `[code]`, `[hypothesis]`) are defined in the [README](../README.md#conventions). Commands, item numbers and addresses are hexadecimal. Bits are numbered from 0.

None of these commands was observed on the tested unit. Everything below was read in `Manager.exe` `[code]`. Each vehicle model uses only part of them, and the MCU of a given model may fill the fields differently.

## Units

One byte holds the units of the vehicle `[code 00128db8, 00128d68]`. It is received and sent as [parameter](mcu-protocol.md#parameters) `25`.

| Bits | Quantity | Values |
|---|---|---|
| 0 | Distance | `0` km, `1` mi |
| 1 | Speed | `0` km/h, `1` mph |
| 2 | Pressure | `0` bar, `1` psi |
| 3–4 | Consumption | `0` mpg (US), `1` mpg (UK), `2` l/100 km, `3` km/l `[code 00125e44]` |
| 5–6 | Volume | `0` liters, `1` gallons (US), `2` gallons (UK) `[code 00126190, 00126278]` |
| 7 | Temperature | `0` °C, `1` °F |

The unit only changes the display. Distances, speeds and consumption are always received in km, km/h and l/100 km, and converted by `Manager.exe`.

## Doors

Command `29`, 2 bytes `[code 0012e054, 0012bb14]`. A bit set means open.

| Byte | Bit | Door |
|---|---|---|
| 1 | 7 | Front left |
| 1 | 6 | Front right |
| 1 | 5 | Rear left |
| 1 | 4 | Rear right |
| 1 | 2 | Bonnet |
| 1 | 1 | Boot |
| 1 | 0 | Fuel tank |
| 2 | 7 | Rear window |

## Seat belts and airbag

Command `2C`, 2 bytes, with 2 bits per item `[code 0012e054, 0012bb14]`. `0` and `1` are the two states of the indicator, `2` hides it and `3` makes it blink.

| Byte | Bits | Item |
|---|---|---|
| 1 | 0–1 | Front left |
| 1 | 2–3 | Front right |
| 1 | 4–5 | Rear left |
| 1 | 6–7 | Rear center |
| 2 | 0–1 | Rear right |
| 2 | 2–3 | Airbag |

## Trip computer

Distances are in km, speeds in km/h, consumption in units of 0.1 l/100 km and durations in minutes. 16-bit values are big-endian, and `FFFF` means not available `[code 0012e054, 0012bb14, 00125d90, 001262b4]`.

| Command | Content |
|---|---|
| `30` | Distance to destination (2 bytes), range (2 bytes), current consumption (2 bytes) |
| `31`, `32` | Trips A and B: distance (2 bytes), average consumption (2 bytes), average speed (1 byte) |
| `41` | Current consumption (2 bytes). Added to a graph of 480 points, labeled in seconds |
| `42` | Consumption (2 bytes). Added to a graph of 15 points, labeled in minutes |
| `43` | Odometer (3 bytes), range (2 bytes), driving time (2 bytes), average consumption (2 bytes), average speed (1 byte) |
| `44` | Vehicle identification number, up to 18 characters. Ignored if the length is not `13` |
| `46` | Compass: 1 unused byte and the heading in degrees (2 bytes) |

Command `2D` carries one item at a time: item number, followed by 2 bytes unless noted.

| Item | Content |
|---|---|
| `01` | Odometer, 3 bytes |
| `02` | Range |
| `03` | Trip shown on the screen: `1` A, `2` B |
| `04` | Economy mode: minutes, seconds, state. `FF` means not available |
| `06` | Previous average consumption |
| `07` | Average consumption |
| `11`, `21` | Average consumption of trips A and B |
| `12`, `22` | Average speed of trips A and B, in the second byte |
| `13`, `23` | Duration of trips A and B |
| `14`, `24`, `25` | Distance of trip A (`14`) or B, in units of 0.1 km |
| `15` | Distance of trip A, in km |
| `30` | Engine oil level |
| `31` | Engine oil state |
| `40` | Next service: distance in units of 100 km (2 bytes) and days (2 bytes) |
| `41` | Next inspection, same format |

Command `33` clears the trip computer. It is sent by the clear button: trip shown on the screen (`0`, `1` A, `2` B) and a 16-bit value `[code 000ab774, 0001e0bc]`.

Command `49` is the energy flow of hybrid vehicles, 1 byte each: battery level, engine to wheels, engine to motor, motor to wheels, motor to battery `[code 0012e054, 0012bb14]`. `FF` means not available.

## Tire pressure

Command `2B`, 6 bytes, for the sensor type named `BMCS` `[code 0013a828, 0013875c, 0013a60c]`:

| Byte | Content |
|---|---|
| 1 | Wheel: `00` front left, `01` front right, `02` rear left, `03` rear right |
| 2–3 | Pressure in kPa, little-endian |
| 4 | Temperature in °C, plus 40 |
| 5 | Obstacle detected by the same device: bit 0 near, bit 1 medium, bit 2 far `[code 00138cb8]` |
| 6 | Flags |

| Flag | Meaning |
|---|---|
| 0–4 | Alarms, each with its own voice message. Bit 2 changes the image of the wheel |
| 5 | Sensor battery |
| 6 | Temperature |

Wheels `80` to `83` carry the same data without triggering alarms. Wheel `10` is a status message, with flags in bits 0 and 4 of the second byte; bit 4 triggers a voice message.

Command `2B` sent to the MCU, with `04` or `05`, requests the data. The difference between the two values was not identified. Other sensor types use a [serial port](hardware.md#serial-ports) instead of the MCU.

## Parking sensors and steering

Command `3B`: type, followed by 1 byte per sensor `[code 00024ef0, 00213b18]`.

| Type | Sensors |
|---|---|
| `01` | 3 rear sensors |
| `02` | 8 sensors: 4 rear, then 4 front |

In each byte, the high nibble is the number of steps of the scale and the low nibble is the current step, with `0` for no obstacle.

Command `2F` is a 15-bit value with a sign in bit 15, likely the steering angle `[hypothesis]`. `Manager.exe` 2.99.0 stores it and does not use it `[code 00025040]`.

Command `2E` controls the window titled *Auto Park* `[code 00129c28, 001365b4, 00136868]`. `00` closes it. `01` to `64` and `65` to `C8` are positions from 1 to 100, with one image for each range.

## Climate control

### State, command `28`

5 bytes `[code 00122b04, 00123f14]`:

| Byte | Content |
|---|---|
| 1 | Left temperature |
| 2 | Right temperature |
| 3 | Low nibble: air direction. High nibble: fan speed |
| 4 | Flags |
| 5 | Flags |

Temperatures are in units of 0.5 °C. `01` is the minimum (*LO*), `F0` the maximum (*HI*) and `FF` not available. In the first byte, `C0` to `CF` is a level from 0 to 15 instead of a temperature.

| Air direction | Outlets | Air direction | Outlets |
|---|---|---|---|
| `1` | Head | `5` | Windshield |
| `2` | Head and feet | `6` | Windshield and head |
| `3` | Feet | `7` | All |
| `4` | Windshield and feet | | |

| Byte | Bits | Function |
|---|---|---|
| 4 | 6–7 | Air conditioning: `0` not available, `1` on, `2` off |
| 4 | 5 | Maximum cooling |
| 4 | 4 | Automatic |
| 4 | 2–3 | Air circulation: `1` inside, `2` outside |
| 4 | 1 | Separate temperatures |
| 4 | 0 | Economy |
| 5 | 7 | Windshield defroster |
| 5 | 6 | Rear defroster |
| 5 | 0 | Show the climate screen even without changes |

### Items, command `45`

Item number and value, in both directions `[code 00122b04, 00131b20, 00132290]`. When sent, `Manager.exe` requests the change.

| Item | Function | Item | Function |
|---|---|---|---|
| `01` | Left temperature | `19` | Separate temperatures |
| `02` | Right temperature | `1A` | Power |
| `03` | Rear temperature | `1B` | Maximum cooling |
| `04`, `05` | Seat heating, left and right | `1C` | Steering wheel heating |
| `06`, `07` | Seat cooling, left and right | `1D` | Windshield heating |
| `0B` | Air to the windshield | `1E` | Rear climate control on |
| `0C` | Air to the head | `1F` | Rear climate control automatic |
| `0D` | Air to the feet | `20` | Rear climate control locked |
| `0E` | Fan level in automatic mode | `21` | Rear fan speed |
| `0F` | Automatic air circulation | `22` | Rear air direction, 1 to 5 |
| `10` | Fan speed | `23` | Mirror heating |
| `11` | Profile: `1` low, `2` medium, `3` high | `24` | Automatic windshield heating |
| `12` | Air circulation | `28` | Auxiliary heating active |
| `13` | Air conditioning | `29` | Auxiliary heating, remaining minutes |
| `14` | Air direction | `2A` | Selected departure time |
| `15`, `16` | Level, left and right | `2B`–`2D` | Departure times 1 to 3 |
| `17` | Windshield defroster | `32` | Maximum defroster |
| `18` | Rear defroster | `33` | Consumption level |

- Received `10` with bit 7 set changes the fan speed without opening the climate screen. When sent, `65` increases and `66` decreases the speed.
- Departure times have 5 bytes: year since 2000, month, day, hour and minute. When sent, the 3 upper bits of the day carry the day of the week `[code 00123d44]`.
- `08` and `50` are only sent. `08` is a button named *My temperature*. `50` reports that the climate screen was opened (`1`) or closed (`0`) `[code 00123648]`.

### Outside temperature, command `27`

Temperature and flags `[code 00122b04]`. The value is in °C plus 100, or in °F plus 60 when the payload has 2 bytes and bit 0 of the flags is set. In bits 6–7 of the flags, `1` shows one decimal place and `2` adds 0.5 °C. `FF` means not available.

## Settings

Command `34` carries the settings of one family of vehicles, 6 bytes in both directions `[code 00128db8, 0012911c, 0012660c]`. The names come from the texts of the settings screen.

| Byte | Bits | Setting |
|---|---|---|
| 1 | 2 | Information chimes |
| 1 | 3 | Warning chimes |
| 1 | 4–5 | Chime volume |
| 1 | 7 | Automatic wiper in reverse gear |
| 2 | 0–2 | Sensitivity of the automatic headlamps |
| 2 | 3 | Exterior lighting when unlocking |
| 2 | 4–5 | Lane change indicator |
| 2 | 6–7 | Exit lighting |
| 3 | 1 | Entry and start |
| 3 | 2 | Automatic locking by the transmission |
| 3 | 3 | Delayed door locking |
| 3 | 4 | Prevent locking with a door open |
| 3 | 5 | Automatic door locking |
| 3 | 6–7 | Automatic door unlocking |
| 4 | 2 | Unlocking with two presses |
| 4 | 3 | Relock doors unlocked by the remote control |
| 4 | 4 | Doors unlocked by the remote control |
| 4 | 5–6 | Feedback when locking by the remote control |
| 4 | 7 | Light feedback when unlocking by the remote control |
| 5 | 7 | Measurement units |
| 6 | 1 | Air conditioning |
| 6 | 2 | Not identified |
| 6 | 3 | Visual parking aid |
| 6 | 4–5 | Guidelines |
| 6 | 6 | Traction control |
| 6 | 7 | Parking assistance |

Command `2A` is used by other families, with an item number and up to 15 bytes in both directions `[code 001266e4]`. Items and values depend on the vehicle and were not mapped.

## Alerts

Command `36`: state (1 byte) and [alert number](vehicle-alerts.md) (2 bytes, big-endian) `[code 0012de94]`.

| State | Function |
|---|---|
| `1` | Add the alert to the list |
| `2` | Remove the alert from the list |
| `5` | Remove all alerts |

## Factory display and audio

Command `3A` is the state of the factory audio sources. The first byte is the type `[code 00127d30]`:

| Type | Content |
|---|---|
| `01` | Radio, 14 bytes |
| `02` | Disc changer, 4 bytes, starting with disc and track |
| `03` | Auxiliary input |
| `04` | Audio adjustment shown on the display, 2 bytes |
| `05` | Disc status and play mode, 5 bytes |
| `06` | USB, 4 bytes |
| `07` | Power: `00` off, other values on |
| `08` | Text |
| `09` | iPod, 4 bytes |
| `0A` | File of a data disc, 5 bytes |
| `51` | Display of the Nissan Qashqai `[code 00128804]` |

Command `40` describes the factory amplifier: up to 9 bytes with the maximum of each adjustment, `FF` when absent `[code 000b17a0]`. The order is volume, bass, middle, treble, balance, fader, two options not identified and the type of equalizer. The center of each adjustment is half of its maximum.

Command `35` sends a button of the factory display, followed by `00` `[code 000ad034]`:

| Button | Function | Button | Function |
|---|---|---|---|
| `01`–`04` | Left, right, up, down | `0C` | Mode |
| `05` | Menu | `0D` | Escape |
| `06` | OK | `0E` | Dark |
| `07` | Cancel | `0F` | Factory settings |
| `08` | Back | `10` | Check |
| `09` | Set | `11` | Refresh the consumption |
| `0A` | Hour | `12` | Wipers in service position |
| `0B` | Minute | `15` | Reset the service interval |

`00`, `13`, `16`, `17` and `1F` to `24` are also used, without a name.

## Telephone of the vehicle

Command `3E`, received: state, length and number `[code 0012e054, 0001f674]`. `00` and `02` end the call and restore the audio, `01` mutes the audio, and other values also open the call screen.

Command `3D`, sent: action, length and number `[code 000abe90, 001359a8]`.

| Action | Function |
|---|---|
| `01` | Dial the number, up to 32 characters |
| `02` | Reject or hang up |
| `03` | Answer |

## Navigation

Command `47`, sent to external displays: next turn of the navigation `[code 0002755c]`.

| Byte | Content |
|---|---|
| 1 | Type of turn, as received from the navigation program |
| 2–3 | Distance multiplied by 10, big-endian |
| 4 | Unit: `0` meters, `1` km, `2` feet, `3` yards, `4` miles |
| 5 | Roundabouts only (types `15` and `27`): number of the exit plus 1 |
| 6–17 | Roundabouts only: 12 positions around the circle. `2` marks the exit |

## Ford SYNC

Command `4B`, received: message, length and data `[code 0012f8ec]`.

| Message | Content |
|---|---|
| `30` | Version, 16 characters |
| `40` | Region: `0` none, `1` America, `2` Europe, `3` China |
| `50` | State of the screen, 7 bytes |
| `51` | One line of the screen: item, 1 byte, two icons and text in UTF-16, big-endian. Items `01`–`05`, `06`–`0A`, `0B`–`0E` and `0F`–`12` belong to four areas |
| `52`, `53` | 3 bytes. Function not identified |
| `70`, `71`, `72` | Text |
| `78` | 3 bytes. Function not identified |
| `79` | 1 byte, sent to the SYNC window |

Command `4B`, sent: `81 01` and a state `[code 0012ff2c, 0012ff34]`, or `C6 02 A1` followed by a button `[code 0012fdb0, 0002367c]`:

| Button | Function | Button | Function |
|---|---|---|---|
| `06` | Information | `17` | `*` |
| `0A`, `0B` | Up and down | `18` | `#` |
| `0C` | OK | `19`, `1A` | Left and right |
| `0D`–`16` | Digits 0 to 9 | `1C`–`1F` | Four buttons without a name |

The state of `81` is `01` when `Manager.exe` starts with the option `ford_sync` enabled, and `00` when it saves its state before shutting down `[code 0001e8a0, 0012aea4, 0001c04c]`. In the program, `0A`, `0B`, `19` and `1A` share the names of the balance screen (*front*, *rear*, *left* and *right*). Their use as arrows is inferred `[hypothesis]`.
