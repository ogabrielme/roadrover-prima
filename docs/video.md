# Video

Source tags (`[car]`, `[code]`, `[hypothesis]`) are defined in the [README](../README.md#conventions). Function addresses refer to `Manager.exe` 2.99.0. Registers and register values are hexadecimal.

## Overview

The display shows either the Windows desktop or an external video input. Switching is done in hardware and covers any window `[car]`. It involves two devices:

- The MCU, with command [`24`](mcu-protocol.md#commands-to-the-mcu)
- The TW88 video chip, at address `45` on `I2C1:`

It is not known whether the MCU command alone is sufficient.

## Reverse camera

The camera is not displayed automatically: the running application must react to the reverse gear event. Sequence used by `Manager.exe` `[car]`, `[code 0008ab5c]`:

1. Receive command `91` from the MCU: `01` engaged, `00` disengaged.
2. Turn the backlight off through [GPIO 0,7](hardware.md#gpio).
3. Send command `24` to the MCU: `06` for the camera, `01` for Windows.
4. Configure the TW88 `[code 001edd20]`.
5. Wait 250 ms.
6. Turn the backlight on.

The backlight is turned off to hide a distorted image during the transition. The wait can be shortened by polling the TW88 until the signal is stable. With this method, the camera was displayed 0.2 to 0.3 s after the reverse gear event `[car]`.

When reverse is disengaged, the camera loses power before the MCU reports the change. The display shows a blue screen for 0.1 to 0.25 s, also with `Manager.exe` `[car]`.

Replacement software should select the Windows input at startup, in case `Manager.exe` was closed while the camera was active.

## TW88 registers

| Register | Function | Source |
|---|---|---|
| `01` | Signal status. Bit 7: no signal. Bits 6 and 3: horizontal and vertical lock `[hypothesis]` | `[car]` |
| `02` | Input selection | `[code]` |
| `10`, `11`, `13`, `14` | Brightness, contrast and color | `[code]` |
| `1C` | Video standard. `0F` enables detection, `08` forces NTSC. When read, bit 7 indicates detection in progress and bits 4–6 the detected standard (0 is NTSC) | `[code 001edbdc]` |
| `44` | Source: `08` camera, `0D` Windows | `[car]` |
| `FF` | Register page | `[car]` |

The signal is stable when `(value of 01) & C8` is equal to `48` `[car]`.

The camera of the tested vehicle is NTSC. While the camera is active, `Manager.exe` reads register `01` every second and forces NTSC after 5 s without a signal `[code 001edbdc]`.

## Register sequences

> [!WARNING]
> These sequences include panel timings for the tested unit (`tw88_tft_config=6`). They are not valid for other display panels.

Values are listed as `register=value`, in the order in which they are written. Write `FF=00` first to select page 0 `[code 001edd20]`, `[car]`.

<details>
<summary>Camera</summary>

```
02=48 06=43 42=04 44=08 FF=00 38=8E 4E=66 4F=10 50=00 51=01 52=78 53=50
54=01 55=B0 56=40 5B=00 5C=37 5D=30 5E=00 5F=00 65=80 66=00 67=00 68=00
6B=00 70=20 BD=08 BF=00 C3=00 C4=40 C7=00 C8=00 C9=04 CA=04 CB=00 CC=00
CD=00 CE=00 CF=00 D0=C9 D1=7C D2=FF D3=87 D4=00 FF=00 12=2F 17=37 71=85
72=85 73=85 74=7A 75=7A 76=7A 78=00 BE=C2 FF=01 40=00 41=00 C0=01 C1=07
C2=00 C3=03 C4=5A C5=00 C6=20 C7=04 C8=00 C9=06 CA=06 CB=30 CD=00 D0=00
D1=F0 D2=F0 D3=F0 D4=00 D5=00 D6=10 D7=70 D8=00 D9=10 DA=80 E0=00 E1=00
E2=00 E3=00 F0=00 F1=00 F2=00 FF=00 D5=3F 08=16 09=F0 0A=1F 0B=D0 07=02
62=7C 6A=99 60=D8 69=CD 61=80 63=00 49=20 47=88 48=C2 4D=10 4C=24 4A=0C
4B=0C 40=00 B0=40 41=20 B6=34 B2=B7 B3=48 B4=80 B5=20 BB=11 B7=06 B8=02
B9=36 BA=E0 FF=01 80=20 83=1F 84=46 FF=00 1C=0F 10=20 11=62 13=80 14=80
FF=00 9C=10
```

</details>

<details>
<summary>Windows</summary>

```
42=04 44=0D 63=10 FF=00 70=20 78=00 FF=00 71=80 72=80 73=80 74=80 75=80
76=80 49=30 47=97 48=B5 4D=10 4C=F5 4A=0F 4B=0F 40=06 B0=40 41=03 B6=33
B2=E8 B3=00 B4=32 B5=E8 BB=12 B7=0D B8=02 B9=01 BA=E0 FF=01 80=20 83=1F
84=44 FF=00 FF=00 9C=10
```

</details>

## Display performance

Measured on the tested unit, with a 712×480 image in RGB565 `[car]`:

| Operation | Time |
|---|---|
| Copy from an application buffer to the screen | 9.4 ms |
| Copy from a bitmap allocated by the display driver | 2.5 ms |
| `AlphaBlend` | 328 ms |
| Copy in memory | 5.7 ms |

`AlphaBlend` is not practical for full-screen composition. A software implementation took 15 ms for the same area.

Vertical synchronization is available through the driver event `VSyncEvent` and through `WaitForVerticalBlank` in DirectDraw `[car]`.
