# Analyzing `Manager.exe`

`Manager.exe` is the factory application of the head unit. It contains the serial protocols, the register values of the audio and video chips and the logic that connects them. This guide describes the method used to obtain the findings documented in this repository.

Source tags (`[car]`, `[code]`, `[hypothesis]`) are defined in the [README](../README.md#conventions). Addresses refer to version 2.99.0.

> [!IMPORTANT]
> `Manager.exe` and its decompiled code are copyrighted. Work on a copy extracted from your own device, keep the output in the `private` folder and publish only descriptions of the behavior.

## Properties of the executable

| Property | Value |
|---|---|
| Format | PE for Windows CE, machine type `01C2` (Thumb), with ARM code |
| Base address | `00010000`. It is loaded at this address, so the addresses in the file match the ones in memory |
| Language | C++, with virtual functions and without symbols |
| Texts | UTF-16, except for a few in ASCII |
| Windows functions | Imported from `coredll.dll` by ordinal |
| Floating point | Performed by `coredll.dll` functions, such as `__muld` and `__utod` |
| Functions | About 12,400 |

## Preparation

Required files:

| File | Source |
|---|---|
| `Manager.exe`, `LANG.DLL` | [file_collector](../tools/file_collector/README.md) or [memory_dump](../tools/memory_dump/README.md) |
| `coredll.json` | [list_exports.py](../tools/firmware/README.md#names-of-the-windows-functions), from a system image |

Required program: [Ghidra](https://github.com/NationalSecurityAgency/ghidra). Tested with version 12.2.

Import the file, name the Windows functions and create the functions that Ghidra does not recognize, in a single command:

```
analyzeHeadless private/ghidra roadrover -import private/Manager.exe -processor ARM:LE:32:v6 -scriptPath tools/ghidra -postScript NameCoredllImports.java private/coredll.json -postScript Decompile.java private/pointers.c pointers
```

`analyzeHeadless` is in the `support` folder of Ghidra. The folder `private/ghidra` must exist. The processor of the head unit is an ARMv6. Without `-processor`, Ghidra selects ARMv8. Errors about `Exception Data` and `TypeDescriptor` are expected. The project can then be opened in the Ghidra window.

The scripts are described in [tools/ghidra](../tools/ghidra/README.md).

### Functions that Ghidra does not recognize

Virtual functions and window message handlers are only referenced by tables of pointers. In version 2.99.0, the automatic analysis finds 10,074 functions, and the request `pointers` creates another 2,288. Among them is the initialization of the MCU port, `0001f458`.

If a reference is listed as `outside a function`, use `create:ADDRESS` with the start of the function.

## Decompiling

A single file with all the functions can be searched with common text tools:

```
analyzeHeadless private/ghidra roadrover -process Manager.exe -noanalysis -readOnly -scriptPath tools/ghidra -postScript Decompile.java private/manager.c all
```

Specific functions can be requested by address, by text or by the Windows function they call:

```
... -postScript Decompile.java private/output.c function:000ace1c text:CMD_VIDEO_SWITCH import:DeviceIoControl
```

## Starting points

### Log messages

`Manager.exe` has a debug log. `000ed7a0` receives a tag, a format string and its parameters, and is called from about 1,000 functions. The format strings describe the function that contains them, and the tags identify the subject:

| Tag | Subject |
|---|---|
| `MCU_V2` | MCU protocol |
| `BCSP_SER`, `BC05FL`, `BC5ROM`, `BT` | Bluetooth module |
| `SA7741`, `AUDIO` | Sound |
| `VIDEO`, `CCD` | Video sources and reverse camera |
| `RADIO`, `RDS` | Radio |
| `IPOD`, `iAP2` | iPod |
| `NAVI`, `SKIN`, `DVD`, `TPMS`, `CAR_IF` | Other functions |

The log can also be recorded on the head unit, with [recorder](../tools/recorder/README.md). A log line in a recording leads to the function that writes it.

### Texts of the interface

`0010c23c` returns a text of the interface from its number. [list_texts.py](../tools/firmware/README.md#texts-of-the-interface) lists the numbers. For example, `IDS_BT_A2DP` is number 300, so the code that uses it contains `FUN_0010c23c(300)`. In the decompiled code, numbers may appear in decimal or hexadecimal. Numbers from `F000` are not texts: the value itself is returned as a character `[code 0010c23c]`.

### Device names and Windows functions

Texts such as `COM0:`, `COM2:`, `I2C1:` and `RDO1:` lead to the functions that open the devices. `import:DeviceIoControl` lists the functions that access the drivers.

### Known functions

| Address | Function |
|---|---|
| `0001f458` | Timers of the main window. Opens the MCU port and requests the version |
| `00013834` | Messages of the main window |
| `00015e80` | Posts a message to the main window |
| `0001cd18` | Steering wheel keys |
| `00025040` | Reverse gear |
| `00050958` | Dispatches the events of the Bluetooth module |
| `000658d4` | Builds the requests to the Bluetooth module |
| `00065a3c`, `00065f2c` | Open and configure `COM0:` |
| `0007a3b0` | Panel buttons |
| `000a9b50` | Checksum of the MCU frames |
| `000a9c84` | Names of the MCU commands |
| `000aa068` | Builds and queues a frame to the MCU |
| `000aa530` | Sends the queued frames and retransmits them |
| `000aa7e8` | Dispatches the commands received from the MCU |
| `000ac058`, `000ac0c4`, `000ac140` | Send an MCU command with 1, 2 or 3 bytes of payload |
| `000ace1c` | Selects the video source |
| `000ed7a0` | Writes to the debug log |
| `0010c23c` | Text of the interface, from its number |
| `0019e838`, `0019e89c` | GPIO output and input |
| `0019ed74` | Opens `I2C1:` and `I2C2:` |
| `0019eed8`, `0019f3d4` | I2C transfers |
| `001e5b6c` | Volume |

## Example: video source command

Objective: determine the payload of the MCU command that selects the video source.

1. **Find a text.** `text:CMD_VIDEO_SWITCH` shows that the text is used by a single function, `000a9c84`. It receives a number and returns the name of the command. `CMD_VIDEO_SWITCH` corresponds to `24`.
2. **Find who uses it.** `000a9c84` is called by `000aa068`, which writes `FF`, `AA` or `BB`, the command, the length, the payload and the result of `000a9b50` to a buffer. This is the frame format, and `000a9b50` is the checksum.
3. **Follow the callers.** `000aa068` is called by short functions that receive the command and the payload as parameters. `000ac058` sends one byte.
4. **Find the command.** Searching for calls to `000ac058` with the value `0x24` leads to `000ace1c`. It converts the number of the source used by `Manager.exe` to the payload:

   | Source in `Manager.exe` | Payload |
   |---|---|
   | 0 | `00` |
   | 1, 14 | `01` |
   | 2 | `02` |
   | 3, 4 | `04` |
   | 5, 7 | `03` |
   | 6 | `0A` |
   | 8 | `05` |
   | 9 | `06` |
   | 10, 13 | `09` |
   | 11 | `07` |
   | 12 | `08` |

5. **Identify the values.** The callers of `000ace1c` indicate what each source is. The frame `FF AA 24 01 06 23` is therefore the selection of source 9.
6. **Confirm on the head unit.** A recording made while the reverse gear is engaged contains the same frame. The value `06` is then documented as the rear camera, `[car]`. The values that were not observed remain `[code]`.

## Interpreting the output

| In the decompiled code | Meaning |
|---|---|
| `DAT_000acf08` near the function address | Constant stored after the function: usually a pointer to a text or to a variable. The script shows the text in a comment |
| `(**(code **)(*param_1 + 0x18))(param_1)` | Call to a virtual function, at offset `18` of the table of the object |
| `(*(code *)*DAT_0010c270)(...)` | Indirect call to an imported function. The script shows its name in a comment |
| `if ((*DAT != 0) && (*DAT != 2))` before `FUN_000ed7a0` | Check of the log level. It can be ignored |
| `FUN_00020cbc(local_14)` at the end | Stack protection check. It can be ignored |
| `switchD_...`, repeated blocks | Large `switch`. The dispatchers `000aa7e8` and `00050958` have this form |

To read a constant that is not shown, use [read_address.py](../tools/firmware/README.md#values-and-texts-of-managerexe). Variables without an initial value only exist on the running head unit.

Decompiled code can be wrong, especially in the number and type of parameters. When a value matters, check the disassembly.

## Verifying a finding

A finding obtained from the code shows what `Manager.exe` can do, not what happens on a specific vehicle: many functions belong to other models. Before using a finding:

1. Look for it in a recording made with [recorder](../tools/recorder/README.md) while using the function on the head unit.
2. If it does not appear, document it as `[code]`.
3. Before sending a command to a device, confirm that `Manager.exe` sends it on the same model, with the same values and after the same initialization.

> [!CAUTION]
> Do not send unknown commands to the MCU to observe the result. Its firmware is stored in a separate chip, without a backup or a recovery procedure.

## Other versions

Addresses change with every version, and texts rarely do. To find a function in another version, search for the texts it uses. `CMD_VIDEO_SWITCH`, `CCD: %02X` and `BCSP_SER` are present in 2.99.0, 2.99.8 and 3.00.5. Older versions differ more: 2.93.2 only has `SOUND_START_EVENT` and `COM2:` from the examples above.

The same method applies to other programs of the system, such as `Start.exe`, and to the modules extracted with [rom.py](../tools/firmware/README.md#system-images). `NameCoredllImports.java` can be used with any of them.
