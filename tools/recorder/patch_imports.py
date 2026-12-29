"""Creates a copy of Manager.exe that calls recorder.dll instead of the matching functions of coredll.dll.

usage: python tools/recorder/patch_imports.py Manager.exe recorded.exe

Only the import table changes: a new one goes to a new section at the end of the file. The code and the address of every imported
function stay the same. The result is checked before it is written. It contains the manufacturer's code: do not redistribute it.
"""
import struct
import sys

# ordinal in coredll.dll: ordinal in recorder.dll (see coredll.def and recorder.def)
REPLACED = {168: 1, 553: 2, 170: 3, 171: 4, 179: 5, 557: 6, 2668: 7, 1527: 8, 495: 9, 493: 10, 480: 11, 528: 12, 461: 13, 456: 14,
            464: 15, 463: 16, 859: 17, 118: 18, 119: 19}
NAMES = {168: 'CreateFileW', 553: 'CloseHandle', 170: 'ReadFile', 171: 'WriteFile', 179: 'DeviceIoControl', 557: 'KernelIoControl',
         2668: '_vsnwprintf_s', 1527: 'GetEventData', 495: 'CreateEventW', 493: 'CreateProcessW', 480: 'ShellExecuteEx',
         528: 'LoadLibraryW', 461: 'RegOpenKeyExW', 456: 'RegCreateKeyExW', 464: 'RegSetValueExW', 463: 'RegQueryValueExW',
         859: 'DispatchMessageW', 118: 'SetCommState', 119: 'SetCommTimeouts'}
ESSENTIAL = {168, 553, 170, 171, 179}       # without them, nothing is recorded
LIBRARY = b'recorder.dll\0'
BY_ORDINAL = 0x80000000


class Executable:
    def __init__(self, data):
        self.data = data
        if data[:2] != b'MZ':
            sys.exit('not an executable')
        self.pe = self.u32(60)
        self.sections = self.u16(self.pe + 6)
        self.optional = self.pe + 24
        self.table = self.optional + self.u16(self.pe + 20)
        self.imports = self.optional + 104          # entry 1 of the data directory

    def u16(self, offset):
        return struct.unpack_from('<H', self.data, offset)[0]

    def u32(self, offset):
        return struct.unpack_from('<I', self.data, offset)[0]

    def offset(self, address):
        for i in range(self.sections):
            _, start, size, offset = struct.unpack_from('<4I', self.data, self.table + 40 * i + 8)
            if start <= address < start + size:
                return address - start + offset
        sys.exit('address %x is outside the file' % address)

    def name(self, address):
        offset = self.offset(address)
        return bytes(self.data[offset:self.data.index(b'\0', offset)])

    def descriptors(self):
        result, offset = [], self.offset(self.u32(self.imports))
        while self.u32(offset + 12):
            result.append(struct.unpack_from('<5I', self.data, offset))
            offset += 20
        return result

    def entries(self, descriptor):
        result, offset = [], self.offset(descriptor[0] or descriptor[4])
        while value := self.u32(offset):
            result.append(value)
            offset += 4
        return result

    def slots(self):
        """What the loader puts at each address of the import table: (library, entry)."""
        return {d[4] + 4 * i: (self.name(d[3]).lower(), entry) for d in self.descriptors() for i, entry in enumerate(self.entries(d))}


def patch(original):
    exe = Executable(bytearray(original))
    descriptors = exe.descriptors()
    coredll = [d for d in descriptors if exe.name(d[3]).lower() == b'coredll.dll']
    if len(coredll) != 1:
        sys.exit('unexpected import table: coredll.dll appears %d times' % len(coredll))
    coredll = coredll[0]
    entries = exe.entries(coredll)
    imported = {e & 0xFFFF for e in entries if e & BY_ORDINAL}
    missing = set(REPLACED) - imported
    if missing & ESSENTIAL:
        sys.exit('not imported by ordinal: ' + ', '.join(NAMES[n] for n in sorted(missing & ESSENTIAL)))

    # Neighboring entries from the same library share a descriptor, so that every function keeps its address.
    groups = []
    for i, entry in enumerate(entries):
        ours = bool(entry & BY_ORDINAL) and entry & 0xFFFF in REPLACED
        if not groups or groups[-1][0] != ours:
            groups.append((ours, i, []))
        groups[-1][2].append(BY_ORDINAL | REPLACED[entry & 0xFFFF] if ours else entry)

    last = struct.unpack_from('<4I', exe.data, exe.table + 40 * (exe.sections - 1) + 8)
    start = last[1] + last[0] + 0xFFF & ~0xFFF
    header = exe.table + 40 * exe.sections
    if start != exe.u32(exe.optional + 56) or len(exe.data) % 0x200:
        sys.exit('unexpected file layout')
    if header + 40 > exe.u32(exe.table + 20) or any(exe.data[header:header + 40]):
        sys.exit('no room for another section header')

    others = [d for d in descriptors if d is not coredll]
    table_size = 20 * (len(groups) + len(others) + 1)
    section = bytearray(table_size) + LIBRARY
    section += bytes(-len(section) % 4)
    for i, (ours, first, group) in enumerate(groups):
        struct.pack_into('<5I', section, 20 * i, start + len(section), 0, 0, start + table_size if ours else coredll[3],
                         coredll[4] + 4 * first)
        section += struct.pack('<%dI' % (len(group) + 1), *group, 0)
    for i, d in enumerate(others):
        struct.pack_into('<5I', section, 20 * (len(groups) + i), *d)
    used = len(section)
    section += bytes(-used % 0x200)

    struct.pack_into('<8s6I2HI', exe.data, header, b'.import', used, start, len(section), len(exe.data), 0, 0, 0, 0, 0x40000040)
    struct.pack_into('<H', exe.data, exe.pe + 6, exe.sections + 1)
    struct.pack_into('<I', exe.data, exe.optional + 56, start + (used + 0xFFF & ~0xFFF))
    struct.pack_into('<2I', exe.data, exe.imports, start, table_size)
    return bytes(exe.data + section), missing, header


def verify(original, patched, header):
    """Every import resolves to the same function or to its replacement, and nothing else changed."""
    before, after = Executable(original), Executable(patched)
    a, b = before.slots(), after.slots()
    assert a.keys() == b.keys(), 'imported addresses changed'
    for address, (library, entry) in a.items():
        ordinal = entry & 0xFFFF
        ours = library == b'coredll.dll' and entry & BY_ORDINAL and ordinal in REPLACED
        assert b[address] == ((LIBRARY[:-1], BY_ORDINAL | REPLACED[ordinal]) if ours else (library, entry)), 'wrong import'
    changed = {i for i in range(before.u32(before.table + 20)) if original[i] != patched[i]}
    allowed = {before.pe + 6, *range(before.optional + 56, before.optional + 60), *range(before.imports, before.imports + 8),
               *range(header, header + 40)}
    assert changed <= allowed, 'unexpected change in the headers'
    end = before.u32(before.table + 20)
    assert original[end:] == patched[end:len(original)], 'unexpected change in the sections'


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[1], 'rb') as f:
        original = f.read()
    patched, missing, header = patch(original)
    verify(original, patched, header)
    with open(sys.argv[2], 'wb') as f:
        f.write(patched)
    print('%s: %d of %d functions replaced' % (sys.argv[2], len(REPLACED) - len(missing), len(REPLACED)))
    if missing:
        print('not used by this version, so not recorded: ' + ', '.join(NAMES[n] for n in sorted(missing)))


if __name__ == '__main__':
    main()
