# Ghidra scripts

Scripts for the analysis of `Manager.exe` and other Windows CE programs in [Ghidra](https://github.com/NationalSecurityAgency/ghidra). Tested with version 12.2 and `Manager.exe` 2.99.0. The method is described in [Analyzing `Manager.exe`](../../docs/analyzing-manager.md).

| Script | Function |
|---|---|
| `NameCoredllImports.java` | Names the functions imported from `coredll.dll` by ordinal |
| `Decompile.java` | Decompiles functions to a text file, with the texts and the imported functions they use |

## Use in the Ghidra window

1. In *Window > Script Manager*, add this folder with *Manage Script Directories*.
2. Run the scripts from the *Roadrover* category. The files and requests are asked for.

`NameCoredllImports.java` needs the file created by [list_exports.py](../firmware/README.md#names-of-the-windows-functions).

## Use from the command line

```
analyzeHeadless private/ghidra roadrover -process Manager.exe -noanalysis -readOnly -scriptPath tools/ghidra -postScript Decompile.java private/output.c REQUEST...
```

| Request | Result |
|---|---|
| `all` | Every function |
| `function:ADDRESS` | The function that contains the address |
| `create:ADDRESS` | Same, creating the function if it does not exist |
| `pointers` | Functions referenced only by tables of pointers, creating them |
| `text:TEXT` | Functions that use a text |
| `refs:ADDRESS` | List of references, without decompiling |
| `import:NAME` | Functions that use an imported function |
| `@FILE` | Requests read from a file, one per line. Recommended for texts with spaces |

With `-readOnly`, the functions created are not saved in the project. Run `pointers` once without it, and `all` includes them from then on.

On the test computer, importing `Manager.exe` took 2 minutes, `all` took 1 minute and a few functions took 12 seconds. The project cannot be open in the Ghidra window at the same time.

## Risks

- **Copyright.** The output is derived from the manufacturer's code. Keep it in the `private` folder and do not publish it.
- **Accuracy.** `pointers` recognizes the start of a function by its first instruction. Some of the functions created may be incorrect.
