"""Lists and extracts the contents of a Windows CE system image (NK.bin or TINYNK.bin, B000FF format).

usage: python tools/firmware/rom.py NK.bin                       lists the modules and files
       python tools/firmware/rom.py NK.bin folder name [name...] extracts the sections of the named modules

Each section goes to a file named MODULE_ADDRESS.bin, with the address relative to the module base. Sections and files marked as
compressed are not decompressed.
"""
import os
import struct
import sys
from collections import namedtuple

COMPRESSED = 0x2000

Module = namedtuple('Module', 'name attributes time_low time_high size e32 o32 load')
File = namedtuple('File', 'name attributes time_low time_high size stored_size load')
Section = namedtuple('Section', 'virtual_size address stored_size data real_address flags')


class Rom:
    def __init__(self, path):
        with open(path, 'rb') as f:
            image = f.read()
        if image[:7] != b'B000FF\n':
            sys.exit('not a B000FF image')
        self.start, length = struct.unpack_from('<2I', image, 7)
        self.memory = bytearray(length + 0x10000)
        offset = 15
        while offset + 12 <= len(image):
            address, size, checksum = struct.unpack_from('<3I', image, offset)
            offset += 12
            if not address:             # the last record holds the entry point
                break
            data = image[offset:offset + size]
            if sum(data) & 0xFFFFFFFF != checksum:
                sys.exit('wrong checksum in the record at address %x' % address)
            self.memory[address - self.start:address - self.start + size] = data
            offset += size
        if self.read(self.start + 0x40, 4) != b'ECEC':
            sys.exit('the image has no table of contents')
        table = self.u32(self.start + 0x44)
        header = struct.unpack('<17I2H3I', self.read(table, 84))
        module_count, file_count = header[4], header[12]
        address = table + 84
        self.modules, self.files = [], []
        for _ in range(module_count):
            attributes, low, high, size, name, e32, o32, load = struct.unpack('<8I', self.read(address, 32))
            self.modules.append(Module(self.text(name), attributes, low, high, size, e32, o32, load))
            address += 32
        for _ in range(file_count):
            attributes, low, high, size, stored, name, load = struct.unpack('<7I', self.read(address, 28))
            self.files.append(File(self.text(name), attributes, low, high, size, stored, load))
            address += 28

    def read(self, address, size):
        return bytes(self.memory[address - self.start:address - self.start + size])

    def u32(self, address):
        return struct.unpack('<I', self.read(address, 4))[0]

    def text(self, address):
        return self.read(address, 260).split(b'\0')[0].decode('latin1')

    def module(self, name):
        for m in self.modules:
            if m.name.lower() == name.lower():
                return m
        sys.exit('module not found: ' + name)

    def sections(self, module):
        """Base address, entry point and sections of a module."""
        count, _, entry, base = struct.unpack('<2H2I', self.read(module.e32, 12))
        return base, entry, [Section(*struct.unpack('<6I', self.read(module.o32 + 24 * i, 24))) for i in range(count)]


def main():
    if len(sys.argv) not in (2, *range(4, 100)):
        sys.exit(__doc__)
    rom = Rom(sys.argv[1])
    if len(sys.argv) == 2:
        for m in rom.modules:
            print('module %-32s %9d bytes' % (m.name, m.size))
        for f in rom.files:
            print('file   %-32s %9d bytes%s' % (f.name, f.size, ' compressed' if f.stored_size < f.size else ''))
        return
    os.makedirs(sys.argv[2], exist_ok=True)
    for name in sys.argv[3:]:
        module = rom.module(name)
        base, entry, sections = rom.sections(module)
        print('%s: base %08x, entry %08x' % (module.name, base, base + entry))
        for s in sections:
            size = min(s.stored_size, s.virtual_size) if not s.flags & COMPRESSED else s.stored_size
            path = os.path.join(sys.argv[2], '%s_%x.bin' % (os.path.basename(module.name), s.address))
            with open(path, 'wb') as f:
                f.write(rom.read(s.data, size))
            print('  %08x %8d bytes flags %08x%s -> %s' % (base + s.address, s.virtual_size, s.flags,
                                                          ' compressed' if s.flags & COMPRESSED else '', path))


if __name__ == '__main__':
    main()
