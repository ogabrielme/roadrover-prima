"""Extracts the files of the FAT partitions of disk.bin, the dump of DSK1: made by dump.exe. The dump is not modified.

usage: python tools/memory_dump/extract_disk.py disk.bin            lists the partitions
       python tools/memory_dump/extract_disk.py disk.bin folder     extracts the files, one folder per partition
"""
import os
import struct
import sys

SECTOR = 2048


def partitions(disk):
    """The partition table: (type, first sector, number of sectors)."""
    disk.seek(0)
    table = disk.read(512)
    if table[510:] != b'\x55\xaa':
        sys.exit('no partition table')
    for i in range(4):
        entry = table[446 + 16 * i:462 + 16 * i]
        if entry[4]:
            yield entry[4], *struct.unpack('<2I', entry[8:])


class Fat16:
    def __init__(self, disk, start):
        self.disk, self.start = disk, start * SECTOR
        boot = self.read(0, 512)
        self.sector, per_cluster, reserved, copies, self.root_entries, _, _, fat_size = struct.unpack('<HBHBHHBH', boot[11:24])
        if boot[510:] != b'\x55\xaa' or not self.sector or not per_cluster or not fat_size:
            raise ValueError('not a FAT16 partition')
        self.cluster = per_cluster * self.sector
        table = self.read(reserved * self.sector, fat_size * self.sector)
        self.next = struct.unpack('<%dH' % (len(table) // 2), table)
        self.root = (reserved + copies * fat_size) * self.sector
        self.data = self.root + -(-self.root_entries * 32 // self.sector) * self.sector

    def read(self, offset, size):
        self.disk.seek(self.start + offset)
        return self.disk.read(size)

    def chain(self, cluster):
        parts, seen = [], set()
        while 2 <= cluster < min(0xFFF0, len(self.next)) and cluster not in seen:
            seen.add(cluster)
            parts.append(self.read(self.data + (cluster - 2) * self.cluster, self.cluster))
            cluster = self.next[cluster]
        return b''.join(parts)

    def files(self, directory=None, path=()):
        """Every file, as (path, declared size, data). Folders have no data."""
        directory = self.read(self.root, self.root_entries * 32) if directory is None else directory
        long_name = {}
        for i in range(0, len(directory), 32):
            entry = directory[i:i + 32]
            if not entry[0]:
                break
            if entry[0] == 0xE5:            # deleted
                long_name = {}
                continue
            if entry[11] == 0x0F:           # part of a long name
                long_name[entry[0] & 31] = entry[1:11] + entry[14:26] + entry[28:32]
                continue
            if long_name:
                name = b''.join(long_name[k] for k in sorted(long_name)).decode('utf-16le', 'replace').split('\0')[0]
            else:
                name = entry[:8].decode('cp850').rstrip()
                extension = entry[8:11].decode('cp850').rstrip()
                name += '.' + extension if extension else ''
            long_name = {}
            cluster, size = struct.unpack('<HI', entry[26:32])
            if entry[11] & 0x08 or name in ('.', '..'):
                continue
            if entry[11] & 0x10:
                yield path + (name,), 0, None
                yield from self.files(self.chain(cluster), path + (name,))
            else:
                yield path + (name,), size, self.chain(cluster)[:size]


def safe(name):
    """A name taken from the dump cannot lead outside the output folder."""
    name = ''.join('_' if c in '<>:"/\\|?*' or c < ' ' else c for c in name).rstrip(' .')
    return name or '_'


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    with open(sys.argv[1], 'rb') as disk:
        for number, (kind, start, count) in enumerate(partitions(disk), 1):
            print('partition %d: type %02x, sectors %d to %d, %d MB' % (number, kind, start, start + count - 1, count * SECTOR >> 20),
                  end='')
            try:
                fat = Fat16(disk, start)
            except (ValueError, struct.error):
                print(', not FAT16')
                continue
            print(', FAT16')
            total = short = size_total = 0
            for path, size, data in fat.files():
                if data is None:
                    if len(sys.argv) == 3:
                        os.makedirs(os.path.join(sys.argv[2], 'partition%d' % number, *map(safe, path)), exist_ok=True)
                    continue
                total, size_total = total + 1, size_total + size
                if len(data) != size:
                    short += 1
                    print('  incomplete:', '/'.join(path))
                if len(sys.argv) == 3:
                    target = os.path.join(sys.argv[2], 'partition%d' % number, *map(safe, path))
                    os.makedirs(os.path.dirname(target), exist_ok=True)
                    with open(target, 'wb') as f:
                        f.write(data)
            print('  %d files, %d MB, %d incomplete' % (total, size_total >> 20, short))


if __name__ == '__main__':
    main()
