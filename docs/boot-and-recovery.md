# Boot process and recovery

Source tags (`[car]`, `[code]`, `[hypothesis]`) are defined in the [README](../README.md#conventions). Function addresses refer to `Manager.exe` 2.99.0.

## Boot sequence

1. The bootloader (EBOOT) checks the SD card for update files. See [System update files](#system-update-files).
2. Windows CE starts and runs `Start.exe`.
3. `Start.exe` runs `\StaticStore\I9\Manager.exe` when the `StaticStore` volume is mounted `[code]`. It does not monitor the process: once closed, `Manager.exe` is not restarted `[car]`.
4. For each SD card or USB drive, `Start.exe` runs `RR_AUTORUN.mscr` from the root of the volume `[car]`.

`Start.exe` was analyzed in system versions V1.74 and V1.80. The behavior was confirmed on V1.76.

## Autorun

`RR_AUTORUN.mscr` is executed by MortScript 4.11b5, included in the system image. It runs when a volume is inserted and at startup, 6 to 8 s after power-on. It does not depend on `Manager.exe` and also works when `Manager.exe` is frozen `[car]`.

```
ErrorLevel( "syntax" )
If ( FileExists( "\Storage Card\App\app.exe" ) )
  Run( "\Storage Card\App\app.exe" )
EndIf
```

Commands available in this version `[code]`:

| Category | Commands |
|---|---|
| Processes | `Run( exe [, parameters] )`, `RunWait`, `Kill( "program.exe" )`, `ProcExists` |
| Files | `Copy( from, to [, overwrite] )`, `XCopy( from\*.*, folder [, overwrite [, subfolders]] )`, `Delete`, `MkDir`, `WriteFile( file, text [, append] )`, `FileExists`, `DirExists`, `FileSize` |
| Interface | `Message`, `SleepMessage( seconds, text [, title [, OK button]] )` |
| Flow | `If` / `Else` / `EndIf`, `Sleep( ms )` |

Scripts should contain ASCII characters only.

System versions up to V1.68 use `RR_AUTORUN.ini` instead `[code]`.

## Running custom software

Executables built with [CeGCC](https://github.com/MaxKellermann/cegcc-build) that import only `coredll.dll` run without modification `[car]`. A program started from the SD card that does not write to the internal storage is fully removed by taking out the card and restarting.

### Replacing `Manager.exe` at runtime

`Manager.exe` can be closed and replaced by another program until the next restart `[car]`. It initializes the audio and video chips at startup, and these keep their configuration after it is closed `[car]`. Observed initialization order:

1. Main window created: class `Roadrover Manager`, title `MAGR`
2. MCU version received
3. TW88 video chip configured
4. `SOUND_START_EVENT` signaled `[code 000aa698]`
5. SAF7741, TDA7801 and AKM configured, completed 0.9 s after the event

Closing it before step 5 completes may leave the head unit without audio or camera `[hypothesis]`.

After `Manager.exe` is closed, the replacement program is responsible for Bluetooth, volume, buttons and the reverse camera. Power off is still handled by the MCU `[car]`.

## System update files

> [!CAUTION]
> These files rewrite the internal storage. This procedure was not tested.

The bootloader looks for the following files in the root of the SD card `[code]`:

| File | Effect |
|---|---|
| `_eboot_` | Bootloader update |
| `_format_` | Erases the internal storage |
| `Logo.bmp` | Replaces the boot logo and rewrites the partition table. 16 or 24 bits per pixel, up to the display resolution |
| `chain.lst`, `chain.bin`, `TINYNK.bin`, `NK.bin` | Rewrite the operating system |

`Manager.exe` writes `\Storage Card\Logo.bmp` when an image is selected as the boot logo `[code 00028e5c]`. The bootloader processes this file at the next startup if the card is still inserted.

System images are specific to the hardware variant. Images for 128 MB units and images labeled `U1`, `BC6`, `XVGA` or `A6` are not compatible with the tested unit.

## Backup

Back up the internal storage before making any change. A complete backup covers:

- Files in `\StaticStore` and `\NAND FLASH`
- The full `DSK1:` device, which also contains Windows and the registry
- The raw NAND chip, including the 56 blocks not exposed by Windows

[File collector](../tools/file_collector/README.md) copies the files and the registry. [Memory dump](../tools/memory_dump/README.md) copies `DSK1:` and the raw chip.

A raw copy of the chip took 4 min 33 s `[car]`. Restoring a full image was not tested. The MCU firmware is not included in any of these backups.

Backups contain personal data. `gpspara*.bin`, in `\NAND FLASH`, stores the last GPS position, and `\NAND FLASH\Profile` stores Bluetooth data. Do not publish them.

## Recovering from a `Manager.exe` crash

A corrupted skin or skin cache can crash `Manager.exe` at every startup. The cached images in `\StaticStore\I9\Skins\Cache` are a possible cause: the size of the header is taken from the file and read into a 56-byte stack buffer without a limit, so a corrupted header can overwrite the stack `[code 0006e084]`.

The tested unit was recovered through autorun with the following steps `[car]`:

1. Back up `\StaticStore\I9` and `\NAND FLASH` to the SD card.
2. Close `Manager.exe`, if it is holding the files open.
3. Replace the faulty `.rrui` file in `\StaticStore\I9\Skins` with a skin known to work, keeping the file name.
4. Delete `\StaticStore\I9\Skins\Cache\*.bmp`. The cache is rebuilt automatically.
5. Remove the card and restart.

Delete a file only after confirming that its backup is complete.

This procedure requires a working Windows installation, since autorun depends on `Start.exe`.

### Methods that did not work

| Method | Reason |
|---|---|
| Replacing the navigation program (`iGO8.EXE`) and pressing the navigation button | The button is handled by `Manager.exe` |
| `system\start.exe`, `update.exe` or `2577\autorun.exe` on the SD card | Not used in this situation |
| `RR_AUTORUN.ini` | Only supported up to system V1.68 |
