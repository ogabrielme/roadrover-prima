"""Shows the contents of an executable at an address of the decompiled code, such as the value of a DAT_ or PTR_ symbol.

usage: python tools/firmware/read_address.py Manager.exe ADDRESS [text | u32 | i32 | float | bytes] [count]

ADDRESS is hexadecimal. The default is one value of each type. Text is UTF-16.
"""
import struct
import sys


class Executable:
    def __init__(self, path):
        with open(path, 'rb') as f:
            self.data = f.read()
        pe = struct.unpack_from('<I', self.data, 60)[0]
        count = struct.unpack_from('<H', self.data, pe + 6)[0]
        optional = pe + 24
        table = optional + struct.unpack_from('<H', self.data, pe + 20)[0]
        base = struct.unpack_from('<I', self.data, optional + 28)[0]
        self.sections = []          # address, size in the file, offset in the file
        for i in range(count):
            _, address, size, offset = struct.unpack_from('<4I', self.data, table + 40 * i + 8)
            self.sections.append((base + address, size, offset))

    def read(self, address, size):
        for start, length, offset in self.sections:
            if start <= address < start + length:
                return self.data[offset + address - start:offset + min(address - start + size, length)]
        sys.exit('%08x is not in the file: it is a variable or an invalid address' % address)

    def values(self, address, kind, count=1):
        code = {'u32': 'I', 'i32': 'i', 'float': 'f'}[kind]
        return struct.unpack('<%d%s' % (count, code), self.read(address, 4 * count))

    def text(self, address, limit=1000):
        data = self.read(address, 2 * limit)
        for i in range(0, len(data) - 1, 2):
            if data[i:i + 2] == b'\0\0':
                data = data[:i]
                break
        return data.decode('utf-16le', 'replace')


def main():
    if not 3 <= len(sys.argv) <= 5:
        sys.exit(__doc__)
    exe, address = Executable(sys.argv[1]), int(sys.argv[2], 16)
    count = int(sys.argv[4], 0) if len(sys.argv) > 4 else 1
    for kind in sys.argv[3:4] or ('u32', 'i32', 'float', 'text'):
        if kind == 'text':
            print('text ', ascii(exe.text(address)))
        elif kind == 'bytes':
            print('bytes', exe.read(address, count).hex(' '))
        elif kind in ('u32', 'i32', 'float'):
            print('%-5s' % kind, *('%08x' % v if kind == 'u32' else '%g' % v if kind == 'float' else v
                                  for v in exe.values(address, kind, count)))
        else:
            sys.exit(__doc__)


if __name__ == '__main__':
    main()
