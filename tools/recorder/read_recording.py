"""Converts a recording made by recorder.dll to text.

usage: python tools/recorder/read_recording.py rec_HHMMSS.bin [--calls | --bluetooth] [--only TEXT...]

By default, prints a timeline with the MCU packets, Bluetooth messages, I2C transfers and GPIO accesses decoded.
  --calls      prints every recorded call, with the raw data
  --bluetooth  prints only the messages of the Bluetooth module (BCSP channel 13)
  --only       prints only the lines that contain one of the texts

Recordings contain contacts, phone numbers and Bluetooth addresses.
"""
import argparse
import re
import struct
import sys
from collections import namedtuple

KINDS = ('? OPEN CLOSE READ WRITE IOCTL TEXT EVENT CREATE_EVENT PROCESS SHELL LIBRARY REG_OPEN REG_WRITE REG_READ MESSAGE SERIAL FILE '
         'WAVE START LOST KIOCTL').split()
HEADER = struct.Struct('<HBBIIIII')
MARK = 0xA55A
BLUETOOTH, MCU = 'COM0:', 'COM2:'
I2C_TRANSFER, GPIO_ACCESS = 0x220004, 0x220404
WM_LBUTTONDOWN, WM_LBUTTONUP = 0x201, 0x202

Record = namedtuple('Record', 'time kind a b c data')       # time in seconds since the start of the recording


def records(data):
    position, start = 0, None
    while position + HEADER.size <= len(data):
        mark, kind, _, ticks, a, b, c, size = HEADER.unpack_from(data, position)
        position += HEADER.size
        if mark != MARK or kind >= len(KINDS) or position + size > len(data):
            print('recording truncated or damaged at byte', position - HEADER.size, file=sys.stderr)
            return
        start = ticks if start is None else start
        yield Record((ticks - start) / 1000, KINDS[kind], a, b, c, data[position:position + size])
        position += size


# ---- text

def text(data):
    return data.decode('utf-16le', 'replace')


def text_and_rest(data):
    """A text, its terminator and what follows."""
    i = 0
    while i + 1 < len(data) and data[i:i + 2] != b'\0\0':
        i += 2
    return text(data[:i]), data[i + 2:]


def printable(data):
    return ''.join(chr(x) if 32 <= x < 127 else '.' for x in data)


def registry_value(kind, data):
    return repr(text(data).rstrip('\0')) if kind in (1, 2, 7) else data.hex(' ')


def date(data):
    year, month, _, day, hour, minute, second, _ = struct.unpack('<8H', data)
    return '%d-%02d-%02d %02d:%02d:%02d' % (year, month, day, hour, minute, second)


# ---- protocols

def bcsp_crc(data):
    crc = 0xFFFF
    for x in data:
        for i in range(8):
            crc = crc >> 1 ^ 0x8408 if (crc ^ x >> i) & 1 else crc >> 1
    return int('{:016b}'.format(crc)[::-1], 2)


Packet = namedtuple('Packet', 'channel sequence ack reliable payload error')


class Bcsp:
    """Splits a stream of bytes in BCSP packets, undoing the SLIP encoding."""
    def __init__(self):
        self.pending, self.inside = b'', False

    def feed(self, data):
        for x in data:
            if x == 0xC0:
                if self.inside and self.pending:
                    yield self.decode(self.pending)
                self.pending, self.inside = b'', True
            elif self.inside:
                self.pending += bytes([x])

    @staticmethod
    def decode(raw):
        raw = raw.replace(b'\xdb\xdc', b'\xc0').replace(b'\xdb\xdd', b'\xdb')
        if len(raw) < 4:
            return Packet(None, 0, 0, False, raw, 'too short')
        flags, low, high, _ = raw[:4]
        payload, errors = raw[4:], []
        if sum(raw[:4]) & 255 != 255:
            errors.append('bad header')
        if flags & 0x40:
            if len(payload) < 2 or bcsp_crc(raw[:-2]) != int.from_bytes(raw[-2:], 'big'):
                errors.append('bad CRC')
            payload = payload[:-2]
        if len(payload) != low >> 4 | high << 4:
            errors.append('size %d' % (low >> 4 | high << 4))
        return Packet(low & 15, flags & 7, flags >> 3 & 7, bool(flags & 0x80), payload, ', '.join(errors))


def module_message(packet):
    """Type, declared size and content of a message on channel 13."""
    if packet.channel != 13 or len(packet.payload) < 8:
        return None
    _, _, kind, size = struct.unpack_from('<4H', packet.payload)
    return kind, size, packet.payload[8:]


class Mcu:
    """Splits a stream of bytes in MCU packets, as text."""
    def __init__(self):
        self.pending = b''

    def feed(self, data):
        z = self.pending + data
        while True:
            start = z.find(b'\xff')
            if start:
                loose = z if start < 0 else z[:start]
                if loose.strip(b'\r\n') or start > 0:
                    yield repr(loose)
                z = b'' if start < 0 else z[start:]
            if len(z) < 4:
                break
            if z[1] == 0x55:
                yield 'ok %02x' % z[2]
                z = z[4:]
            elif z[1] in (0xAA, 0xBB):
                size = z[3] + 5
                if len(z) < size:
                    break
                yield '%02x: %s%s' % (z[2], z[4:size - 1].hex(' '), ' (bb)' if z[1] == 0xBB else '')
                z = z[size:]
            else:
                yield '?? ' + z[:2].hex()
                z = z[1:]
        self.pending = z


class Ioctl:
    """A DeviceIoControl call: input, output buffer before the call, and result."""
    def __init__(self, data):
        n, m, _, self.milliseconds = struct.unpack_from('<4I', data)
        self.input, self.before, self.output = data[16:16 + n], data[16 + n:16 + n + m], data[16 + n + m:]
        self.i2c = struct.unpack('<15I', self.before) if len(self.before) == 60 else None

    def i2c_fields(self):
        """Chip address (7 bits), register, register size, whether it is a read."""
        v = self.i2c
        return v[0] >> 1, v[11], v[3] if v[12] else v[5], bool(v[12])


# ---- output

class Names:
    """Names of the open files, events and registry keys, by handle."""
    def __init__(self):
        self.names = {}

    def __getitem__(self, handle):
        return self.names.get(handle, '%x' % handle)

    def update(self, r):
        if r.kind == 'OPEN' and not r.c:
            self.names[r.a] = text(r.data)
        elif r.kind == 'CREATE_EVENT':
            self.names[r.a] = text(r.data)
        elif r.kind == 'REG_OPEN' and not r.c:
            self.names[r.b] = '%s\\%s' % (self[r.a], text(r.data))
        elif r.kind == 'CLOSE':
            self.names.pop(r.a, None)


def describe(r, names):
    """The description of the records that are shown in the same way in the timeline and in the list of calls."""
    if r.kind == 'OPEN':
        return text(r.data) + (' ERROR %d' % r.c if r.c else '')
    if r.kind == 'START':
        return date(r.data)
    if r.kind == 'CREATE_EVENT':
        return text(r.data)
    if r.kind == 'EVENT':
        return '%s = %x' % (names[r.a], r.b)
    if r.kind in ('PROCESS', 'SHELL'):
        program, parameters = text_and_rest(r.data)
        return '%s %s -> %d' % (program, text(parameters), r.a)
    if r.kind == 'LIBRARY':
        return '%s -> %x' % (text(r.data), r.a)
    if r.kind == 'REG_OPEN':
        return '%s\\%s' % (names[r.a], text(r.data)) + (' ERROR %d' % r.c if r.c else '')
    if r.kind in ('REG_WRITE', 'REG_READ'):
        name, value = text_and_rest(r.data)
        return '%s\\%s = %s' % (names[r.a], name, registry_value(r.b, value)) + (' ERROR %d' % r.c if r.c else '')
    if r.kind == 'SERIAL':
        return '%s %s %s' % (names[r.a], 'settings' if r.b == 1 else 'timeouts', r.data.hex(' '))
    if r.kind == 'LOST':
        return '%d records lost' % r.a
    return '%x %x %x %s' % (r.a, r.b, r.c, r.data.hex(' '))


def calls(data):
    names, streams = Names(), {}
    for r in records(data):
        extra = []
        if r.kind in ('READ', 'WRITE'):
            what = '%s %d: %s' % (names[r.a], r.b, r.data.hex(' '))
            if names[r.a] == BLUETOOTH:
                for p in streams.setdefault(r.kind, Bcsp()).feed(r.data):
                    extra.append('channel %s seq %d ack %d%s%s | %s' % (p.channel, p.sequence, p.ack, ' reliable' if p.reliable else '',
                                                                       ' ERROR: ' + p.error if p.error else '', p.payload.hex(' ')))
        elif r.kind == 'CLOSE':
            what = names[r.a]
        elif r.kind == 'IOCTL':
            io = Ioctl(r.data)
            if r.b == I2C_TRANSFER and io.i2c:
                chip, register, _, is_read = io.i2c_fields()
                what = '%s chip %02x reg %x %s %s' % (names[r.a], chip, register, 'read' if is_read else 'write', io.output.hex(' '))
            else:
                what = '%s %x sends %s gets %s' % (names[r.a], r.b, io.input.hex(' '), io.output.hex(' '))
            what += ' (%d ms)%s' % (io.milliseconds, '' if r.c else ' FAILED')
        elif r.kind == 'TEXT':
            what = text(r.data).rstrip('\n')
        elif r.kind == 'MESSAGE':
            what = 'msg %x w %x l %x window %x' % (r.a, r.b, r.c, struct.unpack('<I', r.data)[0])
        elif r.kind == 'FILE':
            what = '%s %d: %s' % (names[r.a], r.b, r.data[:200].hex(' '))
        else:
            what = describe(r, names)
        names.update(r)
        yield r.time, r.kind, what
        for line in extra:
            yield r.time, 'BT ' + ('<-' if r.kind == 'READ' else '->'), line


def bluetooth(data):
    names, streams = Names(), {}
    for r in records(data):
        if r.kind in ('READ', 'WRITE') and names[r.a] == BLUETOOTH:
            for packet in streams.setdefault(r.kind, Bcsp()).feed(r.data):
                if message := module_message(packet):
                    kind, size, content = message
                    note = '' if size == len(content) else ' (%d of %d bytes)' % (len(content), size)
                    yield r.time, '<-' if r.kind == 'READ' else '->', '%04x %3d%s  %s  %s' % (kind, size, note, content.hex(' '),
                                                                                             printable(content))
        names.update(r)


def timeline(data):
    names, packets, mcu = Names(), {}, {}
    line, line_time = '', 0
    for r in records(data):
        arrow = '<-' if r.kind == 'READ' else '->'
        if r.kind == 'TEXT':        # Manager.exe writes a line of its log in several parts
            line_time = line_time if line else r.time
            line += text(r.data)
            if line.endswith('\n') or len(line) > 1500:
                yield line_time, 'LOG', re.sub(r'^\[\s*(\S*)\s+\d\d:\d\d:\d\d\s+\S+\] ', r'\1: ', line.rstrip())
                line = ''
        elif r.kind in ('READ', 'WRITE') and names[r.a] == BLUETOOTH:
            for packet in packets.setdefault(r.kind, Bcsp()).feed(r.data):
                if message := module_message(packet):
                    yield r.time, 'BT ' + arrow, '%04x  %s  %s' % (message[0], message[2].hex(' '), printable(message[2]))
                elif packet.channel == 2:
                    yield r.time, 'BCCMD ' + arrow, packet.payload.hex(' ')
        elif r.kind in ('READ', 'WRITE') and names[r.a] == MCU:
            for packet in mcu.setdefault(r.kind, Mcu()).feed(r.data):
                yield r.time, 'MCU ' + arrow, packet
        elif r.kind in ('READ', 'WRITE'):
            yield r.time, names[r.a] + ' ' + arrow, r.data.hex(' ')
        elif r.kind == 'IOCTL':
            io, failed = Ioctl(r.data), '' if r.c else ' FAILED'
            if r.b == I2C_TRANSFER and io.i2c:
                chip, register, size, is_read = io.i2c_fields()
                # registers longer than one byte are sent in the order they have in memory
                shown = register.to_bytes(4, 'little')[:3].hex() if size > 4 else '%02x' % register
                yield r.time, 'I2C', '%02x %s %s %s%s' % (chip, shown, 'read' if is_read else '=', io.output.hex(), failed)
            elif r.b == GPIO_ACCESS and len(io.input) == 16:
                yield r.time, 'GPIO', '%d,%d output=%d level=%d' % struct.unpack('<4I', io.input) + \
                    (' read ' + io.output.hex() if io.output else '')
            else:
                yield r.time, 'IOCTL', '%s %x sends %s gets %s%s' % (names[r.a], r.b, io.input.hex(' '), io.output.hex(' '), failed)
        elif r.kind == 'EVENT':
            yield r.time, 'EVENT', describe(r, names)
        elif r.kind == 'MESSAGE' and r.a in (WM_LBUTTONDOWN, WM_LBUTTONUP):
            yield r.time, 'TOUCH', '%d,%d window %x%s' % (r.c & 0xFFFF, r.c >> 16, struct.unpack('<I', r.data)[0],
                                                         ' up' if r.a == WM_LBUTTONUP else '')
        elif r.kind == 'MESSAGE':
            yield r.time, 'MESSAGE', '%x w %x l %x' % (r.a, r.b, r.c)
        elif r.kind == 'FILE':
            yield r.time, 'FILE', '%s %d bytes' % (names[r.a], r.b)
        elif r.kind != 'CLOSE':
            yield r.time, r.kind, describe(r, names)
        names.update(r)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('recording')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--calls', action='store_const', const=calls, dest='mode')
    mode.add_argument('--bluetooth', action='store_const', const=bluetooth, dest='mode')
    parser.add_argument('--only', nargs='+', metavar='TEXT')
    options = parser.parse_args()
    sys.stdout.reconfigure(encoding='utf-8')
    with open(options.recording, 'rb') as f:
        data = f.read()
    for time, kind, what in (options.mode or timeline)(data):
        line = '%9.3f %-12s %s' % (time, kind, what)
        if not options.only or any(t in line for t in options.only):
            print(line)


if __name__ == '__main__':
    main()
