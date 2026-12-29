"""Runs recorder.dll on a PC, with a simulated Windows CE, and checks that every call is passed on unchanged and recorded.

usage: python tools/recorder/simulate.py

Requires: unicorn. Build the tool first, with make -C tools recorder.
"""
import glob
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.join(ROOT, 'tools', 'simulator')]

import read_recording
from wince import INVALID, Report, WinCE, ordinals


def main():
    folder = os.path.join(ROOT, 'build', 'simulation', 'recorder')
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder + '/card/Recorder')
    ce = WinCE(folder + '/card', '\\Storage Card\\Recorder\\I9\\recorded.exe', ordinals(HERE + '/coredll.def'))
    dll = ce.load(os.path.join(ROOT, 'build', 'recorder', 'Recorder', 'I9', 'recorder.dll'))
    report = Report()
    received, threads = [], []

    # The functions of coredll.dll: each one keeps its arguments and returns a distinct result and error code.
    ERROR = 1234

    def real(name, count, result=1, action=None):
        def function(a):
            received.append((name, tuple(a[:count])))
            if action:
                action(a)
            return ce.fail(ERROR, result)
        ce.api[name] = function

    def create_thread(a):
        threads.append(a[2])
        return 0x99

    def create_file(a):
        name = ce.text(a[0])
        if name.startswith('\\Storage Card\\Recorder\\rec_'):
            return ce.api_CreateFileW(a)
        received.append(('CreateFileW', tuple(a[:7])))
        return ce.fail(ERROR, {'COM0:': 0x10, 'COM2:': 0x20, 'I2C1:': 0x30, '\\NAND FLASH\\a.dat': 0x40}.get(name, INVALID))

    def write_file(a):
        if a[0] in ce.handles:
            return ce.api_WriteFile(a)
        received.append(('WriteFile', tuple(a[:5])))
        return ce.fail(ERROR, 1)

    reply = bytes.fromhex('ffaa22010122')

    def read_file(a):
        ce.write(a[1], reply)
        ce.put32(a[3], len(reply))

    transfer = ce.allocate(bytes.fromhex('0a0b0c'))
    i2c = struct.pack('<15I', 0x38 << 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0x7, 0, transfer, 3)
    ce.api.update(CreateThread=create_thread, CreateFileW=create_file, WriteFile=write_file)
    real('ReadFile', 5, action=read_file)
    real('CloseHandle', 1)
    real('DeviceIoControl', 8)
    real('KernelIoControl', 6)
    real('GetEventData', 1, 0x10004)
    real('CreateEventW', 4, 0x50)
    real('CreateProcessW', 10)
    real('ShellExecuteEx', 1)
    real('LoadLibraryW', 1, 0x60)
    real('RegOpenKeyExW', 5, 0, lambda a: ce.put32(a[4], 0x70))
    real('RegCreateKeyExW', 9, 0, lambda a: ce.put32(a[7], 0x71))
    real('RegSetValueExW', 6, 0)
    real('RegQueryValueExW', 6, 0)
    real('DispatchMessageW', 1, 5)
    real('SetCommState', 2)
    real('SetCommTimeouts', 2)
    real('_vsnwprintf_s', 5, 4, lambda a: ce.put_text(a[0], 'log\n'))

    def through(name, *arguments, result=1, sets_error=True):
        """Calls the replacement and checks what reached the original function and what came back."""
        received.clear()
        ce.error = 0
        got = ce.call(dll.exports['g' + name if name.startswith('_') else 'g_' + name], *arguments)
        passed = received == [(name, tuple(a & 0xFFFFFFFF for a in arguments))] and got == result
        report.check('%s passed on' % name, passed and (not sets_error or ce.error == ERROR))

    report.check('DllMain', ce.call(dll.exports.get('DllMain', dll.entry), dll.base, 1, 0) == 1 and not threads)
    text, number = ce.allocate, ce.allocate(64)
    through('CreateFileW', text('COM0:'), 0xC0000000, 0, 0, 3, 0, 0, result=0x10)
    through('CreateFileW', text('COM2:'), 0xC0000000, 0, 0, 3, 0, 0, result=0x20)
    through('CreateFileW', text('I2C1:'), 0xC0000000, 0, 0, 3, 0, 0, result=0x30)
    through('CreateFileW', text('\\NAND FLASH\\a.dat'), 0x40000000, 0, 0, 2, 0, 0, result=0x40)
    through('CreateFileW', text('missing'), 0x80000000, 0, 0, 3, 0, 0, result=INVALID)
    through('SetCommState', 0x20, text(28))
    through('SetCommTimeouts', 0x20, text(20))
    through('WriteFile', 0x20, text(bytes.fromhex('ffaa84022000a6')), 7, number, 0)
    through('ReadFile', 0x20, text(64), 64, number, 0)
    message = struct.pack('<4H', 6, 0x201, 0x15A, 2) + b'\x34\x12'
    packet = bytes([0x40, 13 | (len(message) & 15) << 4, len(message) >> 4])
    packet += bytes([~sum(packet) & 255]) + message
    packet += read_recording.bcsp_crc(packet).to_bytes(2, 'big')
    packet = b'\xc0' + packet.replace(b'\xdb', b'\xdb\xdd').replace(b'\xc0', b'\xdb\xdc') + b'\xc0'
    through('WriteFile', 0x10, text(packet), len(packet), number, 0)
    through('WriteFile', 0x40, text(b'data'), 4, number, 0)
    through('DeviceIoControl', 0x30, 0x220004, 0, 0, text(i2c), 60, number, 0)
    through('DeviceIoControl', 0x30, 0x220404, text(struct.pack('<4I', 1, 9, 1, 0)), 16, 0, 0, number, 0)
    through('KernelIoControl', 0x101215C, 0, 0, number, 20, 0)
    through('GetEventData', 0x50, result=0x10004)
    through('CreateEventW', 0, 0, 0, text('Roadrover_Key_Event'), result=0x50)
    through('CreateProcessW', text('a.exe'), text('-x'), 0, 0, 0, 0, 0, 0, 0, 0)
    through('ShellExecuteEx', text(struct.pack('<15I', 60, 0, 0, 0, text('b.exe'), text('-y'), *[0] * 9)))
    through('LoadLibraryW', text('c.dll'), result=0x60)
    through('RegOpenKeyExW', 0x80000002, text('Software'), 0, 0, number, result=0, sets_error=False)
    through('RegCreateKeyExW', 0x80000002, text('New'), 0, 0, 0, 0, 0, number, 0, result=0, sets_error=False)
    through('RegSetValueExW', 0x71, text('Name'), 0, 1, text('value'), 12, result=0, sets_error=False)
    size, kind = text(struct.pack('<I', 4)), text(struct.pack('<I', 4))
    through('RegQueryValueExW', 0x70, text('Value'), 0, kind, text(b'\1\2\3\4'), size, result=0, sets_error=False)
    through('DispatchMessageW', text(struct.pack('<4I', 0x77, 0x201, 1, 200 << 16 | 100)), result=5, sets_error=False)
    through('_vsnwprintf_s', text(64), 32, 31, text('%s'), 0, result=4)
    through('CloseHandle', 0x20)

    report.check('one writer thread', len(threads) == 1)
    ce.sleep_limit = 3
    ce.call(threads[0], 0)
    files = glob.glob(folder + '/card/Recorder/rec_*.bin')
    report.check('recording created', [os.path.basename(f) for f in files] == ['rec_123456.bin'])
    with open(files[0], 'rb') as f:
        data = f.read()
    lines = ['%s %s' % (kind, what) for _, kind, what in read_recording.timeline(data)]
    print('\n'.join(lines))
    for expected in (
            'START 2026-01-01 12:34:56', 'OPEN COM2:', 'OPEN missing ERROR 1234', 'MCU -> 84: 20 00', 'MCU <- 22: 01',
            'BT -> 015a  34 12  4.', 'FILE \\NAND FLASH\\a.dat 4 bytes', 'I2C 38 07 = 0a0b0c', 'GPIO 1,9 output=1 level=0',
            'CREATE_EVENT Roadrover_Key_Event', 'PROCESS a.exe -x -> 1', 'SHELL b.exe -y -> 1', 'LIBRARY c.dll -> 60',
            'REG_OPEN 80000002\\Software', "REG_WRITE 80000002\\New\\Name = 'value'", 'REG_READ 80000002\\Software\\Value = 01 02 03 04',
            'TOUCH 100,200 window 77', 'LOG log'):
        report.check('recorded: ' + expected, expected in lines)
    return report.failed


if __name__ == '__main__':
    sys.exit(bool(main()))
