# Audio

Source tags (`[car]`, `[code]`, `[hypothesis]`) are defined in the [README](../README.md#conventions). Function addresses refer to `Manager.exe` 2.99.0. Registers and register values are hexadecimal. See [Hardware](hardware.md) for the I2C and GPIO interfaces.

## Devices

| Device | Bus and address | Function |
|---|---|---|
| SAF7741 | `I2C1:`, `1C` | Audio DSP and radio: volume, tone, equalizer, delays |
| TDA7801 | `I2C1:`, `6C` | Power amplifier |
| AKM | `I2C1:`, `10` | Input selector |
| Converter | `I2C2:`, `1A` | Selects between the external input and Windows |

The tested board is identified by `Manager.exe` as `MB7741`, with a SAF7741 N125F `[car]`.

`Manager.exe` initializes these devices at startup and loads two DSP programs into the SAF7741: `patch_0.4_tdsp1e.pro` and `patch_0.4_tdsp2.pro`. Both are embedded in the executable at `003fa200` and sent by `001f612c` `[code]`. The devices keep their configuration after `Manager.exe` is closed, so replacement software does not need to repeat the initialization `[car]`.

## Source selection

Sequence for switching to an external source such as Bluetooth, without `Manager.exe` `[car]`:

1. Report the source to the MCU: [`08`](mcu-protocol.md#commands-to-the-mcu) when it opens.
2. Mute the output (see below).
3. Write `21` to `D006F` in the SAF7741, and `00` to register `03` of the AKM.
4. Set GPIO 2,5 to `1` for the external input, or `0` for Windows.
5. Configure the converter with the values below.
6. Report the audio source to the MCU with `23`.
7. Load the tone, equalizer and gain settings of the source.
8. Unmute and raise the volume gradually. `Manager.exe` uses 10 steps of 0.1 s.

Converter registers `[car]`:

| Input | Register = value |
|---|---|
| External | `04=3C` `58=66` `5B=10` `5D=10` `64=16` `66=16` `70=02` `72=02` |
| Windows | `05=B5` `58=03` `5B=18` `5D=40` `5E=00` `60=00` `64=01` `66=01` `70=01` `72=01` |

| Action | Sequence |
|---|---|
| Mute | `D1050` = `FFF`, `D1051` = `008`, GPIO 2,8 = `1`, wait 20 ms, TDA7801 `01` = `80`, output registers = `000` |
| Unmute | Output registers = `800`, TDA7801 `01` = `8C`, GPIO 2,8 = `0` |

When the engine starts and the MCU sends `20 00`, the amplifier must be reinitialized: TDA7801 `00` = `61`, then `01` = `8C` `[car]`, `[code 000ae550]`.

## SAF7741 registers

Registers have 24-bit addresses. Values are 2 or 3 bytes, most significant byte first.

| Register | Function | Source |
|---|---|---|
| `D006E`, `D006F` | Command interface. See [Filters](#filters) and [Commands](#commands) | `[car]` |
| `D1000` | Filter coefficients | `[car]` |
| `D1050`, `D1051` | Volume | `[car]`, `[code 001e5b6c]` |
| `D102D` | Source gain | `[car]`, `[code 001f1364]` |
| `D1023`, `D1025` | Fader and balance, two values each | `[code 001f31a4, 001f32f8]` |
| `D1425` | Bass | `[car]`, `[code 001f3d54]` |
| `D1077`, `D107A` | Headroom for tone and equalizer | `[car]`, `[code 001f344c]` |
| `D106D`, `D106E`, `D1071`–`D1074` | Speaker outputs | `[car]` |
| `D1075`, `D1076` | Center and subwoofer outputs | `[car]`, `[code 001f127c]` |
| `D1084` | Subwoofer phase: `800` for 0°, `7FF` for 180° | `[code 001e508c]` |
| `D0562`–`D0565` | Speaker delays. Write `7FFFFF` to `D0568` after each one | `[code 001f0fd0]` |
| `D10D5`–`D10D8` | Notification volume | `[car]`, `[code 001f5ebc]` |
| `D02B8`, `D1302`, `D1309` | Bass and treble boost | `[code 001f2a84, 001f19bc]` |
| `D1052`, `D1053`, `D104E` | Volume of a second source and navigation. Not observed | `[code]` |

### Number formats

| Format | Encoding |
|---|---|
| Q11 | 12-bit two's complement, `round(x × 2048)`, saturated to −1.0 to 0.9995 |
| Q23 | 24-bit two's complement, `round(x × 8388608)`, saturated |
| Q23 split | Two 12-bit words. Low word: `(v & FFF) >> 1`. High word: `v >> 12` |

In the formulas below, `gain(dB)` is `10^(dB / 20)`.

### Volume

`Manager.exe` uses levels 0 to 30, converted to decibels by the table at `00397228` `[code]`:

| Levels | dB |
|---|---|
| 0–4 | −80, −60, −50, −40, −37 |
| 5–9 | −34, −29, −24, −19, −15 |
| 10–14 | −12, −10, −9, −8, −7 |
| 15–19 | −6, −5, −4, −3, −2 |
| 20–24 | −1, 0.8, 2, 4, 6 |
| 25–30 | 8, 9, 10, 11, 12.5, 16 |

The volume is the product of two Q11 values, `D1050` = −*a* and `D1051` = *b* `[code 001e57b0, 001e5978]`:

| Range | *a* | *b* |
|---|---|---|
| dB ≥ 0 | 1 | `gain(dB − 16)` |
| −12.04 < dB < 0 | `gain(dB)` | `gain(−16)` |
| −44.2 < dB ≤ −12.04 | `gain(−12.04)` | `gain(dB + 12.04 − 16)` |
| dB ≤ −44.2 | `256 × gain(dB − 16)` | 1/256 |

### Source gain

`D102D` = Q11 of `gain(dB − 6.02)`. Gains used by `Manager.exe`:

| Source | dB | Source | dB |
|---|---|---|---|
| Bluetooth | −13 | DVD | −16 |
| Windows | −13 | TV | −10 |
| Phone | −4 | Navigation | −7 |
| Radio | −9 | | |

### Filters

A filter is loaded with three writes `[code 001f0280]`:

1. Coefficients, 2 bytes each, to `D1000`
2. Destination address, 3 bytes, to `D006E`
3. Number of coefficients, 3 bytes, to `D006F`

Peaking filters are calculated at a sample rate of 44,100 Hz:

```
w = 2π × f / 44100
t = w / (2 × Q)              divided by the gain when the gain is below 1
b = −0.5 × (1 − t) / (1 + t)
a = (b + 0.5) / 2
c = (0.5 − b) × cos(w)
```

**Equalizer** `[code 001f4780]`. Q is 1. The coefficients are *a*, *b*, *c* and `(gain − 1) / 4`. In the first five bands, *a*, *b* and *c* use the Q23 split format. All others use Q11.

| Band (Hz) | 62 | 125 | 250 | 500 | 1000 | 2000 | 4000 | 8000 | 16000 |
|---|---|---|---|---|---|---|---|---|---|
| Destination | `2A1` | `2A8` | `2AF` | `2C0` | `2C7` | `2B6` | `2BA` | `2CE` | `2D2` |

**Tone:**

| Control | Range | Implementation | Source |
|---|---|---|---|
| Bass | ±14 dB | `D1425` = Q11 of `(gain(dB) − 1) / 16`. For negative values, `−(gain(−dB) − 1) / 16` | `[code 001f3d54]` |
| Mid | ±6 dB | Filter at `413`, 1000 Hz, Q 0.5. *c*, *b*, *a* in Q23 split with the high word first, then `(gain − 1) / 16` | `[code 001f3f2c]` |
| Treble | ±12 dB | Filter at `426`, 16000 Hz, Q 1. *c*, *b*, *a*, 0, −*a*, `(gain − 1) / 16`, in Q11 | `[code 001f4314]` |

`D107A` and `D1077` are set to Q11 of `gain(−max)`, where *max* is the highest positive gain of the equalizer and tone controls, respectively. This prevents clipping.

**Other filters:**

| Destination | Filter | Source |
|---|---|---|
| `21B`, `225` | Subwoofer low-pass, 50 to 150 Hz. Preceded by command `F2` | `[code 001e6750]` |
| `20B`, `215` | Center high-pass, 20 to 80 Hz. Preceded by command `E6` | `[code 001e6bdc]` |
| `2EB`, `2F3` | Bass and treble boost | `[code 001f2a84]` |
| `121`–`201` | Parametric equalizer, 14 filters with two destinations each. Not observed in use | `[code 001f3534]` |

### Fader, balance and delays

Each fader or balance step attenuates the opposite side by 0, 1, 2, 3, 4, 6, 10, 16, 24, 34 or 46 dB `[code 003fa5fc]`. Both values are Q11 of `−gain(−attenuation)`: `D1023` holds front and rear, `D1025` left and right.

A delay value is `ms × 44.1 + 1`. The maximum used by `Manager.exe` is 3.3 ms. Outputs should be muted while delays are changed.

### Commands

Values written to `D006F` that are not filter lengths:

| Value | Function | Source |
|---|---|---|
| `13` | Select the radio | `[code 001f6a80]` |
| `21` | Select the external input | `[car]`, `[code 001f6a80]` |
| `7E` | Play the button tone | `[car]`, `[code 001f2964]` |
| `E6`, `F2` | Sent before the center and subwoofer filters | `[car]` |

## Speed-dependent volume

`Manager.exe` can raise the volume with the vehicle speed `[code 000af784, 000b0544]`. The speed is rounded down to a multiple of 5 km/h. The increase is 1 dB at 30 km/h and `(speed − 30)^n` dB above it, where *n* is 0.35, 0.4 or 0.5.

## Settings file

Audio settings are stored in `\NAND FLASH\Profile\Audio.ini` `[code 000adb74]`:

| Order | Content |
|---|---|
| 1 | `0400` and `A024` |
| 2 | 26 sets of 16 values, one per source. `3` is phone, `4` Bluetooth and `5` radio |
| 3 | 60 options, numbered `A000` to `A03B` |
| 4 | Two custom equalizer presets |

Each source set contains bass, mid, treble, −1, 24, the equalizer preset and 10 bands. The SAF7741 uses 9 of them.

The options are `[code 000b2674]`:

| Options | Function |
|---|---|
| `A000`–`A002` | Loudness, bass frequency, treble frequency |
| `A003`, `A004` | Gain |
| `A005` | Bluetooth volume |
| `A006`–`A00A` | Subwoofer: enabled, frequency, cutoff frequency, gain, phase |
| `A00B`–`A00E` | Center: enabled, frequency, cutoff frequency, gain |
| `A010`–`A017` | SRS: control, mode, front bass, front focus, rear bass, rear focus, subwoofer bass, center focus |
| `A019`–`A029` | Volume of each source: navigation, Bluetooth, Bluetooth music, radio, auxiliary input, iPod, DVD, AV input, TV, not named, disc changer, not named, chime, not named, USB, digital radio, iPod |
| `A02C`–`A02E` | Key beep, key tone volume, chime volume |
| `A02F`–`A033` | Audio channel, mixer, fade in, ASL, parametric equalizer |
| `A035`–`A038` | Surround, PremiDIA, Dolby, listening position |
| `A039`–`A03B` | CenterPoint, AudioPilot, media volume while the rear camera is shown |

`A00F`, `A018` and `A034` have no name in this list. The options shown depend on the model.

## Open questions

- Left and right assignment of the speaker delays
- Presence of speakers on the center and subwoofer outputs of the tested vehicle
- Radio tuning registers of the SAF7741
