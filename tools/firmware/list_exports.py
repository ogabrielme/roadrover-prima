"""Lists the functions exported by a module of a Windows CE system image, with ordinal and address.

usage: python tools/firmware/list_exports.py NK.bin coredll.dll          text
       python tools/firmware/list_exports.py NK.bin coredll.dll --json   {"ordinal": "name"}

Manager.exe imports coredll.dll by ordinal. The JSON output identifies the functions that appear as Ordinal_N in Ghidra.
"""
import json
import struct
import sys

from rom import COMPRESSED, Rom


def exports(rom, module):
    """(ordinal, address, name) of every exported function."""
    base, _, sections = rom.sections(module)

    def read(address, size):
        for s in sections:
            if s.address <= address < s.address + s.stored_size:
                if s.flags & COMPRESSED:
                    sys.exit('the export table is in a compressed section')
                return rom.read(s.data + address - s.address, size)
        sys.exit('address %x is outside the module' % address)

    table = rom.u32(module.e32 + 0x24)          # the first entry of the data directory
    if not table:
        return []
    first, _, count, functions, names, numbers = struct.unpack('<6I', read(table + 16, 24))
    result = []
    for i in range(count):
        name = read(struct.unpack('<I', read(names + 4 * i, 4))[0], 256).split(b'\0')[0].decode('latin1')
        number = struct.unpack('<H', read(numbers + 2 * i, 2))[0]
        result.append((first + number, base + struct.unpack('<I', read(functions + 4 * number, 4))[0], name))
    return sorted(result)


def main():
    if len(sys.argv) not in (3, 4) or sys.argv[3:] not in ([], ['--json']):
        sys.exit(__doc__)
    rom = Rom(sys.argv[1])
    result = exports(rom, rom.module(sys.argv[2]))
    if len(sys.argv) == 4:
        print(json.dumps({number: name for number, _, name in result}, indent=0))
    else:
        for number, address, name in result:
            print('%5d %08x %s' % (number, address, name))


if __name__ == '__main__':
    main()
