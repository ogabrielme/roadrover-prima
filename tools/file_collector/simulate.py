"""Runs collector.exe on a PC, with a simulated Windows CE and internal storage, and checks the files it creates.

usage: python tools/file_collector/simulate.py

Requires: unicorn. Build the tool first, with make -C tools file_collector.
"""
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'simulator'))

from wince import Jump, Object, Report, WinCE

REG_SZ, REG_BINARY, REG_DWORD, REG_MULTI_SZ = 1, 3, 4, 7
HKLM, HKCU = 0x80000002, 0x80000001
FILES = {
    'StaticStore/I9/Config.ini': b'debug=\t\tint,0\r\n',
    'StaticStore/I9/Skins/Cache/310.bmp': bytes(range(256)) * 40,
    'NAND FLASH/Profile/with space.dat': b'\0' * 3,
    'Windows/empty.txt': b'',
    'Windows/rom_module.dll': b'cannot be copied',
    'Windows/large.bin': bytes((64 << 20) + 1),
}
LONG_FOLDER = 'NAND FLASH/' + '/'.join(['a folder with a long name'] * 14)
LONG_NAME = 'a file name that makes the path longer than the limit of Windows CE'
REGISTRY = {
    HKLM: {'': {}, 'Drivers': {'': (REG_SZ, 'default\0'.encode('utf-16le')), 'Index': (REG_DWORD, struct.pack('<I', 0x1234))},
           'Drivers\\Audio': {'List': (REG_MULTI_SZ, 'one\0two\0\0'.encode('utf-16le')), 'Data': (REG_BINARY, bytes(300)),
                              'Unterminated': (REG_SZ, 'abc'.encode('utf-16le')), 'Large': (REG_BINARY, bytes(5000)),
                              'Open list': (REG_MULTI_SZ, 'three'.encode('utf-16le'))}},
    HKCU: {'': {}, 'Software': {}},
}


def simulate(program='\\Storage Card\\Collector\\collector.exe', done=False):
    folder = os.path.join(ROOT, 'build', 'simulation', 'collector')
    shutil.rmtree(folder, ignore_errors=True)
    card = folder + '/card'
    os.makedirs(card + '/Collector')
    for name, data in FILES.items():
        os.makedirs(os.path.dirname(folder + '/' + name), exist_ok=True)
        with open(folder + '/' + name, 'wb') as f:
            f.write(data)
    os.makedirs(folder + '/StaticStore/empty folder')
    if done:
        with open(card + '/Collector/done.txt', 'wb'):
            pass

    ce = WinCE(card, program)
    for name in ('StaticStore', 'NAND FLASH', 'Windows'):
        ce.drives['\\' + name] = folder + '/' + name

    # A path close to the limit exists only in the listing: the PC may not support it.
    deep = '\\' + LONG_FOLDER.replace('/', '\\')
    entries = ce.entries

    def with_deep_folder(path):
        if path and (deep + '\\').startswith(path + '\\') and path.startswith('\\NAND FLASH\\a folder'):
            rest = deep[len(path) + 1:]
            return [(rest.split('\\')[0], 0x10, 0)] if rest else [(LONG_NAME * 3, 0x20, 1)]
        found = entries(path)
        return found + [('a folder with a long name', 0x10, 0)] if path == '\\NAND FLASH' else found
    ce.entries = with_deep_folder

    def create_directory(a):
        return 1 if 'a folder with a long name' in ce.text(a[0]) else ce.api_CreateDirectoryW(a)

    def copy_file(a):
        return ce.fail(5) if ce.text(a[0]).endswith('rom_module.dll') else ce.api_CopyFileW(a)

    def key(handle):
        return (handle, '') if handle in REGISTRY else (ce.handles[handle].root, ce.handles[handle].path)

    def open_key(a):
        path = ce.text(a[1])
        if path not in REGISTRY[a[0]]:
            return 2
        ce.put32(a[4], ce.new(root=a[0], path=path))
        return 0

    def enumerate_value(a):
        root, path = key(a[0])
        values = list(REGISTRY[root][path].items())
        if a[1] >= len(values):
            return 259
        name, (kind, data) = values[a[1]]
        if len(data) > ce.u32(a[7]):
            return 234
        ce.put_text(a[2], name)
        ce.put32(a[5], kind)
        ce.write(a[6], b'\xee' * 4096)      # nothing in the buffer can be taken for a terminator
        ce.write(a[6], data)
        ce.put32(a[7], len(data))
        return 0

    def enumerate_key(a):
        root, path = key(a[0])
        prefix = path + '\\' if path else ''
        names = [k[len(prefix):] for k in REGISTRY[root] if k and k.startswith(prefix) and '\\' not in k[len(prefix):]]
        if a[1] >= len(names):
            return 259
        ce.put_text(a[2], names[a[1]])
        return 0

    def text_function(text):
        def function(a):
            ce.put_text(a[1], text)
            return len(text)
        return function

    def version(a):
        ce.write(a[0] + 4, struct.pack('<4I', 6, 0, 3122, 3))
        return 1

    def system_parameters(a):
        ce.put_text(a[2], {257: 'Platform name', 258: 'OEM name'}[a[0]])
        return 1

    def process(a):
        ce.write(a[1] + 8, struct.pack('<I', 0x42))
        ce.put_text(a[1] + 36, 'manager.exe')
        return 1

    def fill(count, *values):
        return lambda a: ce.write(a[0] if count else a[1], struct.pack('<%dI' % len(values), *values)) or 1

    ce.api.update(
        CreateDirectoryW=create_directory, CopyFileW=copy_file, RegOpenKeyExW=open_key,
        RegEnumValueW=enumerate_value, RegEnumKeyExW=enumerate_key,
        RegCloseKey=lambda a: ce.api_CloseHandle(a) and 0, GetVersionExW=version, SystemParametersInfoW=system_parameters,
        GetSystemInfo=fill(True, 5, 4096, 0, 0, 1, 1, 2577, 65536, 4), GlobalMemoryStatus=fill(True, 32, 17, 200 << 20, 160 << 20),
        GetDC=lambda a: 1, GetDeviceCaps=lambda a: 16, EnumWindows=lambda a: Jump(a[0], 0x70025C00, 0),
        GetClassNameW=text_function('Roadrover Manager'), GetWindowTextW=text_function('MAGR'),
        GetWindowRect=fill(False, 0, 0, 800, 480), GetWindowThreadProcessId=fill(False, 0x42), IsWindowVisible=lambda a: 1,
        LoadLibraryW=lambda a: 1, GetProcAddressW=lambda a: ce.stub(ce.text(a[1])),
        CreateToolhelp32Snapshot=lambda a: ce.new(), Process32First=process, Process32Next=ce.nothing,
        CloseToolhelp32Snapshot=ce.api_CloseHandle)

    program = ce.load(os.path.join(ROOT, 'build', 'file_collector', 'Collector', 'collector.exe'))
    ce.call(program.entry, program.base)
    return ce, folder


def main():
    report = Report()
    check = report.check
    ce, folder = simulate()
    output = folder + '/card/Collector/'

    def text(name):
        with open(output + name, encoding='utf-16', newline='') as f:
            return f.read()

    def copied(name):
        if not os.path.exists(output + name):
            return None
        with open(output + name, 'rb') as f:
            return f.read()

    for name in ('info.txt', 'tree.txt', 'registry.txt', 'errors.txt'):
        print('----', name)
        print('\n'.join(line[:160] for line in text(name).split('\r\n')))
    check('reached the end', ce.finished)
    check('nothing left open', not ce.handles)
    skipped = ('Windows/rom_module.dll', 'Windows/large.bin')
    check('files copied', all(copied(name) == data for name, data in FILES.items() if name not in skipped))
    check('empty folder created', os.path.isdir(output + 'StaticStore/empty folder'))
    errors = text('errors.txt')
    check('files not copied are listed', 'not copied (code 5): \\Windows\\rom_module.dll' in errors and
          'file too large: \\Windows\\large.bin' in errors and 'not opened' not in errors and copied('Windows/large.bin') is None)
    check('long path is listed', 'path too long: ' in errors)
    check('totals', '4 files copied, 0 MB, 1 failed' in errors)
    tree = text('tree.txt')
    check('tree lists every file', all('\\' + name.replace('/', '\\') + '\t%d\t' % len(data) in tree for name, data in FILES.items()))
    check('tree does not enter the card', '\\Storage Card\\\t' in tree and 'Collector' not in tree)
    registry = text('registry.txt')
    check('registry', all(line in registry for line in (
        '[HKLM\\Drivers]', '"@"="default"', '"Index"=dword:00001234', '[HKLM\\Drivers\\Audio]', '"List"=multi:"one" "two" \r\n',
        '"Unterminated"="abc"\r\n', '(value 3 is too large)', '"Open list"=multi:"three" \r\n', '... (300 bytes)', '[HKCU\\Software]')))
    info = text('info.txt')
    check('system information', all(line in info for line in (
        'Windows CE 6.0 build 3122', 'OEM: OEM name', '800 x 480, 16 bits', '204800 KB, 163840 KB free', '\\USB Disk: not present',
        'class "Roadrover Manager" title "MAGR" (0,0)-(800,480)', '00000042 threads')))
    check('done.txt created', copied('done.txt') is not None)

    ce, folder = simulate(done=True)
    check('does not run again when done.txt exists', os.listdir(folder + '/card/Collector') == ['done.txt'])
    ce, folder = simulate(program='\\StaticStore\\Collector\\collector.exe')
    check('does not run from the internal storage', not os.listdir(folder + '/card/Collector'))
    return report.failed


if __name__ == '__main__':
    sys.exit(bool(main()))
