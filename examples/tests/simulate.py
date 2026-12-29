"""Runs listener.exe and the I2C and GPIO functions on a PC, with a simulated Windows CE, and checks what reaches the drivers.

usage: python examples/tests/simulate.py

Requires: unicorn. Build first, with make -C examples.
"""
import os
import shutil
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'simulator'))

from wince import INVALID, Report, WinCE

BUILD = os.path.join(ROOT, 'build', 'examples')
RECEIVED = [b'\x5c\x0d', bytes.fromhex('ffaa840220'), bytes.fromhex('00a6'), b'STATUS_SLEEP\r\n', bytes.fromhex('ffaa81010282ff555001'),
            bytes.fromhex('ffaa910101ff'), bytes.fromhex('ffaa91010191')]


def listener(card, available):
    shutil.rmtree(card, ignore_errors=True)
    os.makedirs(card + '/Listener')
    ce = WinCE(card, '\\Storage Card\\Listener\\listener.exe')
    received, settings = list(RECEIVED), []

    def create_file(a):
        if ce.text(a[0]) != 'COM2:':
            return ce.api_CreateFileW(a)
        assert a[2] == 0 and a[4] == 3
        return ce.new(name='COM2:') if available else ce.fail(55, INVALID)

    def is_port(handle):
        return getattr(ce.handles[handle], 'name', None) == 'COM2:'

    def read_file(a):
        assert is_port(a[0])
        data = received.pop(0) if received and ce.sleeps % 2 else b''
        ce.write(a[1], data)
        ce.put32(a[3], len(data))
        return 1

    def write_file(a):
        assert not is_port(a[0]), 'the listener wrote to the serial port'
        return ce.api_WriteFile(a)

    def set_state(a):
        settings.append(struct.unpack('<3I3H3B', ce.read(a[1], 21)))
        return 1

    ce.api.update(CreateFileW=create_file, ReadFile=read_file, WriteFile=write_file, GetCommState=ce.success, SetCommState=set_state,
                  SetCommTimeouts=ce.success)
    ce.sleep_limit = 40
    program = ce.load(BUILD + '/Listener/listener.exe')
    ce.call(program.entry, program.base)
    for o in ce.handles.values():       # the program only ends at power-off
        if hasattr(o, 'file'):
            o.file.close()
    with open(card + '/Listener/mcu.txt', encoding='utf-16') as f:
        return f.read().splitlines(), settings


def main():
    report = Report()
    check = report.check
    lines, settings = listener(os.path.join(ROOT, 'build', 'simulation', 'listener'), True)
    print('\n'.join(lines))
    check('packets recorded', [line.split('  ')[1] for line in lines[1:]] == ['84: 20 00', '81: 02', '91: 01'])
    check('port settings: 38400 8N1', [(s[1], *s[6:9]) for s in settings] == [(38400, 8, 0, 0)])
    lines, _ = listener(os.path.join(ROOT, 'build', 'simulation', 'listener'), False)
    check('port in use is reported', len(lines) == 1 and 'error 55' in lines[0])

    ce = WinCE('.', '\\test.exe')
    dll = ce.load(BUILD + '/ports.dll')
    requests = []

    def device_io_control(a):
        requests.append((a[0], a[1], ce.read(a[2], a[3]), ce.read(a[4], a[5])))
        if a[1] == 0x220004:
            fields = struct.unpack('<15I', ce.read(a[4], 60))
            requests[-1] += (ce.read(fields[2], fields[3]), ce.read(fields[4], fields[5]), ce.read(fields[13], fields[14]))
            if fields[12]:
                ce.write(fields[13], bytes(range(1, fields[14] + 1)))
        return 1
    ce.api.update(DeviceIoControl=device_io_control, CreateFileW=lambda a: {'I2C1:': 0x30, 'RDO1:': 0x40}[ce.text(a[0])])
    call = lambda name, *arguments: ce.call(dll.exports[name], *arguments)

    def i2c(name, chip, reg, is_read, clock, sequence, data, *arguments):
        requests.clear()
        result = call(name, bus, chip, *arguments) & 1
        handle, code, sent, request, reading, writing, content = requests[0]
        f = struct.unpack('<15I', request)
        sequence = bytes.fromhex(sequence)
        check(name, result == 1 and len(requests) == 1 and (handle, code, sent) == (0x30, 0x220004, b'') and
              f[:2] == (chip << 1, chip << 1 | 1) and (reading, writing) == ((sequence, b'') if is_read else (b'', sequence)) and
              not any(f[6:10]) and f[10:13] == (clock, reg, is_read) and (is_read or content == data))

    bus = call('i2c_open', ce.allocate('I2C1:'))
    value = ce.allocate(4)
    i2c('i2c_write', 0x45, 0x02, 0, 100000, 'a12364', b'\x44', 0x02, 0x44)
    i2c('i2c_read', 0x45, 0x01, 1, 100000, 'a163a254', b'', 0x01, value)
    check('i2c_read value', ce.read(value, 1) == b'\x01')
    data = ce.allocate(b'\x12\x34\x56\x78')
    i2c('i2c_write_long', 0x1C, 0x5010D0, 0, 200000, 'a123232364', b'\x12\x34\x56\x78', 0xD01050, data, 4)
    i2c('i2c_read_long', 0x1C, 0x5010D0, 1, 200000, 'a1232323a254', b'', 0xD01050, value, 4)
    check('i2c_read_long value', ce.read(value, 4) == b'\x01\x02\x03\x04')
    gpio = call('gpio_open')
    requests.clear()
    check('gpio_set', call('gpio_set', gpio, 2, 8, 1) & 1 and requests == [(0x40, 0x220404, struct.pack('<4I', 2, 8, 1, 1), b'')])
    requests.clear()
    check('gpio_release', call('gpio_release', gpio, 0, 7) & 1 and requests == [(0x40, 0x220404, struct.pack('<4I', 0, 7, 0, 0), b'')])
    return report.failed


if __name__ == '__main__':
    sys.exit(bool(main()))
