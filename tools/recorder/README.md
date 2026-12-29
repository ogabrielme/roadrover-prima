# Recorder

Records what `Manager.exe` exchanges with the device drivers: serial ports, I2C, GPIO, panel buttons, registry and files.

`patch_imports.py` creates a copy of `Manager.exe` that calls `recorder.dll` instead of 19 functions of `coredll.dll`. Each replacement calls the original function, records the data and returns the same result. The code of `Manager.exe` is not modified, and the original file is not replaced: the copy runs from the SD card.

## Files

| File | Function |
|---|---|
| `recorder.c`, `recorder.def` | Source of `recorder.dll` |
| `coredll.def` | Ordinals of the functions imported from `coredll.dll` |
| `patch_imports.py` | Creates the patched copy of `Manager.exe` |
| `RR_AUTORUN.mscr` | Closes `Manager.exe` and starts the patched copy |
| `read_recording.py` | Converts a recording to text |
| `simulate.py` | Test on the PC |

## Supported versions

| `Manager.exe` | Functions replaced |
|---|---|
| 2.99.0 | 19 of 19. Used on the head unit |
| 2.99.8, 3.00.5 | 19 of 19. Import table checked, not executed |
| 2.93.2 | 17 of 19. Import table checked, not executed. The debug log is not recorded |

## Preparation

1. Copy `\StaticStore\I9` from the head unit, for example with [file_collector](../file_collector/README.md).
2. Build the tool with `make -C tools recorder` and copy the contents of `build/recorder` to the root of the card.
3. Copy the contents of `I9` to `Recorder\I9` on the card, **without the `Fonts` folder**.
4. Create the patched copy:

   ```
   python tools/recorder/patch_imports.py private/I9/Manager.exe private/recorded.exe
   ```

5. Copy `private/recorded.exe` to `Recorder\I9` on the card.
6. Optional: to record the debug log of `Manager.exe`, change the `debug` line of `Recorder\I9\Config.ini` from `int,0` to `int,1`.

```
RR_AUTORUN.mscr
Recorder\
  I9\
    Manager.exe
    recorded.exe
    recorder.dll
    Config.ini, LANG.DLL, Skins\, ...
```

## Use

1. Start the head unit and wait for the interface to load. Then insert the card.
2. The script closes `Manager.exe` after 8 s, waits 15 s and starts the patched copy.
3. Use the functions to be recorded. The patched copy works like the original.
4. Turn off the ignition and remove the card.

Each start creates `Recorder\rec_HHMMSS.bin`. The data is written every 0.5 s, so at most the last moments are lost at power-off. `Recorder\script.txt` contains the progress of the script.

```
python tools/recorder/read_recording.py private/rec_123456.bin
```

| Option | Output |
|---|---|
| None | Timeline with MCU packets, Bluetooth messages, I2C and GPIO decoded |
| `--calls` | Every recorded call, with the raw data |
| `--bluetooth` | Messages of the Bluetooth module only |
| `--only TEXT...` | Lines that contain one of the texts. Example: `--only "MCU ->" "MCU <-"` |

The formats are described in [MCU protocol](../../docs/mcu-protocol.md), [Bluetooth protocol](../../docs/bluetooth-protocol.md) and [Hardware](../../docs/hardware.md).

## Risks

> [!CAUTION]
> Recordings contain contacts, phone numbers, call history, track names and Bluetooth addresses. Do not publish them.

- **Internal storage.** The patched copy writes the same settings as the original to `\NAND FLASH\Profile`, such as volume, radio stations and call history `[car]`. `recorder.dll` writes to the card only.
- **Registry.** If the `Fonts` folder is present next to the executable, `Manager.exe` writes the font paths to the registry, in the internal storage `[code 000184bc]`. The registry would then point to files on the card.
- **Loss of functions.** While no copy of `Manager.exe` is running, there is no reverse camera, volume control or Bluetooth. Run the tool with the vehicle parked.
- **Audio.** Closing `Manager.exe` before it finishes the audio configuration may leave the head unit without sound until the next restart `[hypothesis]`.
- **Copyright.** The patched copy contains the code of `Manager.exe`. Do not redistribute it.
- **Lost records.** If the card is too slow, records are discarded. The recording shows how many, as `LOST`.
