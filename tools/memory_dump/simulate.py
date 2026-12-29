"""Runs dump.exe and reader.dll on a PC, with a simulated Windows CE, internal disk and NAND chip, and checks the files they create.

usage: python tools/memory_dump/simulate.py [--driver driver.bin] [case...]

Without --driver, the raw chip stage stops at the driver check, as on an unknown system version. driver.bin is created by a run
of the tool on the head unit and is not included in this repository.
Requires: unicorn. Build the tool first, with make -C tools memory_dump.
"""
import argparse
import contextlib
import io
import multiprocessing
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'simulator'))

from unicorn import UC_HOOK_CODE, UcError
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3
from wince import GENERIC_READ, GENERIC_WRITE, INVALID, Jump, Object, Report, WinCE

CASES = {
    'normal': 'every stage succeeds',
    'offset': 'the driver adds the reserved blocks to every sector number',
    'no_inand': 'the second internal disk is not present',
    'disk_done': 'disk.bin is already on the card',
    'bad_sectors': 'some sectors of DSK1: are unreadable',
    'other_driver': 'the NAND driver is another version',
    'no_reader': 'reader.dll does not load',
    'no_disk': 'DSK1: does not open',
    'huge_disk': 'DSK1: is larger than 4 GB',
    'card_full': 'the card fills up during the dump',
    'no_space': 'there is no space on the card',
    'corrupted': 'the card stores a wrong byte',
    'done': 'done.txt exists',
    'attempted': 'attempted.txt exists',
    'off_card': 'dump.exe is not on the card',
}
SECTOR, SECTORS = 2048, 4037
BLOCKS, PER_BLOCK, RESERVED = 24, 64, 5
BAD_SECTORS, BAD_CHIP = {1234, 1235, SECTORS - 1}, {70, 71}

# addresses in the NAND driver
DRIVER, DRIVER_SIZE, FLASH_DATA = 0xC0291000, 0x127B4, 0xC02A4000
READ_CHIP = 0xC02A0140          # the function below FMD_ReadSector, which accesses the hardware
OTHER_CHIP_FUNCTIONS = 0xC029D384, 0xC02A1F38, 0xC02A1EE8, 0xC02A1F08, 0xC029F3B8


def simulate(case, driver_path):
    folder = os.path.join(ROOT, 'build', 'simulation', 'dump_' + case)
    card, inand = folder + '/card', folder + '/inand'
    for path in (card + '/Dump', inand + '/Audio/Folder with spaces', inand + '/empty'):
        os.makedirs(path, exist_ok=True)
    for path, _, names in os.walk(folder):
        for name in names:
            os.remove(os.path.join(path, name))

    rng = random.Random(7)
    disk = rng.randbytes(SECTOR * SECTORS)
    chip = rng.randbytes(BLOCKS * PER_BLOCK * SECTOR)
    spare = [rng.randbytes(8) for _ in range(BLOCKS * PER_BLOCK)]
    second = {'empty.txt': b'', 'Audio/a.mp3': rng.randbytes(300001), 'Audio/Folder with spaces/b.bin': rng.randbytes(131072)}
    for name, data in second.items():
        with open(inand + '/' + name, 'wb') as f:
            f.write(data)
    for name, data in {'disk_done': ('disk.bin', disk), 'done': ('done.txt', b'x'), 'attempted': ('attempted.txt', b'x')}.items():
        if name == case:
            with open(card + '/Dump/' + data[0], 'wb') as f:
                f.write(data[1])

    ce = WinCE(card, ('\\NAND FLASH' if case == 'off_card' else '\\Storage Card') + '\\Dump\\dump.exe')
    if case != 'no_inand':
        ce.drives['\\iNAND'] = inand
    build = os.path.join(ROOT, 'build', 'memory_dump', 'Dump')
    registry, reader, written = {}, {}, [0]

    def create_file(a):
        name = ce.text(a[0])
        if name == 'DSK1:':
            assert a[1] == GENERIC_READ
            return ce.fail(5, INVALID) if case == 'no_disk' else ce.new(name=name)
        if name == 'RDR1:':
            assert a[1] == GENERIC_READ
            return ce.new(name=name) if reader else ce.fail(55, INVALID)
        if a[1] & GENERIC_WRITE:
            assert name.startswith('\\Storage Card\\Dump\\'), name
        return ce.api_CreateFileW(a)

    def write_file(a):
        o, data = ce.handles[a[0]], ce.read(a[1], a[2])
        if o.name.endswith('.bin'):
            if case == 'card_full' and written[0] + len(data) > 3000000:
                ce.put32(a[3], 0)
                return ce.fail(112)
            if case == 'corrupted' and o.name.endswith('disk.bin') and written[0] == 10 * 131072:
                data = data[:77] + bytes([data[77] ^ 1]) + data[78:]
            written[0] += len(data)
        o.file.write(data)
        o.file.flush()
        ce.put32(a[3], len(data))
        return 1

    def device_io_control(a):
        name = ce.handles[a[0]].name
        if name == 'RDR1:':
            return Jump(reader['RDR_IOControl'], 1, *a[1:4])     # the arguments on the stack are already in place
        assert a[1] in (0x71C00, 0x75C08), 'a disk request other than read: %x' % a[1]
        if a[1] == 0x71C00:
            ce.write(a[4], struct.pack('<6I', SECTORS if case != 'huge_disk' else 1 << 21, SECTOR, 1, 1, SECTORS, 8))
            return 1
        first, count, parts, _, callback, address, size = struct.unpack('<7I', ce.read(a[2], 28))
        assert a[3] == 28 and parts == 1 and not callback and size == count * SECTOR and 0 < count <= SECTORS - first
        if case == 'bad_sectors' and BAD_SECTORS & set(range(first, first + count)):
            return ce.fail(23)
        ce.write(address, disk[first * SECTOR:(first + count) * SECTOR])
        return 1

    def free_space(a):
        result = ce.api_GetDiskFreeSpaceExW(a)
        if case == 'no_space':
            ce.write(a[1], struct.pack('<Q', 10 << 20))
        return result

    def create_key(a):
        assert a[0] == 0x80000002 and a[4] == 1, 'the key must be volatile'
        registry[ce.text(a[1])] = key = Object(values={})
        handle = ce.new()
        ce.handles[handle] = key
        ce.put32(a[7], handle)
        return 0

    def set_value(a):
        data = ce.read(a[4], a[5])
        ce.handles[a[0]].values[ce.text(a[1])] = data.decode('utf-16le')[:-1] if a[3] == 1 else struct.unpack('<I', data)[0]
        return 0

    def activate(a):
        assert registry[ce.text(a[0])].values == {'Dll': '\\Storage Card\\Dump\\reader.dll', 'Prefix': 'RDR', 'Index': 1}
        if case == 'no_reader':
            return ce.fail(126)
        reader.update(ce.load(build + '/reader.dll', 0xD0000000).exports)
        assert {'RDR_Init', 'RDR_Deinit', 'RDR_Open', 'RDR_Close', 'RDR_IOControl'} <= set(reader)
        return ce.new()

    def deactivate(a):
        reader.clear()
        return ce.api_CloseHandle(a)

    ce.api.update(CreateFileW=create_file, WriteFile=write_file, DeviceIoControl=device_io_control, GetDiskFreeSpaceExW=free_space,
                  RegCreateKeyExW=create_key, RegSetValueExW=set_value, RegCloseKey=lambda a: ce.api_CloseHandle(a) and 0,
                  RegDeleteKeyW=lambda a: registry.pop(ce.text(a[1])) and 0, ActivateDeviceEx=activate, DeactivateDevice=deactivate)

    # the real NAND driver, over a simulated chip
    driver = bytes(DRIVER_SIZE)
    if driver_path:
        with open(driver_path, 'rb') as f:
            driver = f.read()[:DRIVER_SIZE]
    if case == 'other_driver':
        driver = driver[:0xCB00] + bytes([driver[0xCB00] ^ 1]) + driver[0xCB01:]
    ce.uc.mem_map(DRIVER, 0x13000)
    ce.write(DRIVER, driver)
    ce.uc.mem_map(FLASH_DATA, 0x90000)
    state = FLASH_DATA + 0x390
    whole = case != 'offset'
    for offset, value in ((0x30, len(chip)), (0x24, 1), (0x1AC, 1), (0x1EC, state), (0x1F0, 0 if whole else RESERVED),
                          (0x1F8, FLASH_DATA + 0x300)):
        ce.put32(state + offset, value)
    ce.write(state + 0x1A5, bytes([11, 6]))
    ce.write(state + 0xE, struct.pack('<H', SECTOR))
    ce.write(FLASH_DATA + 0x518, struct.pack('<3I2H', 0, BLOCKS, PER_BLOCK * SECTOR, PER_BLOCK, SECTOR))
    ce.put32(FLASH_DATA + 0x1BC, whole)

    def chip_function(uc, address, size, _):
        result = 1
        if address == READ_CHIP:
            bank, sector, data, extra = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3))
            assert bank == 0 and sector < BLOCKS * PER_BLOCK
            ce.write(data, chip[sector * SECTOR:(sector + 1) * SECTOR])
            ce.write(extra, spare[sector])
            result = sector not in BAD_CHIP
        uc.reg_write(UC_ARM_REG_R0, int(result))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    for address in (READ_CHIP, *OTHER_CHIP_FUNCTIONS):
        ce.uc.hook_add(UC_HOOK_CODE, chip_function, begin=address, end=address)

    program = ce.load(build + '/dump.exe')
    print('\n====', case + ':', CASES[case])
    try:
        ce.call(program.entry, program.base)
    except (UcError, RuntimeError) as e:
        print(e, 'at %x' % ce.uc.reg_read(UC_ARM_REG_PC))

    def output(name):
        path = card + '/Dump/' + name
        if not os.path.exists(path):
            return None
        with open(path, 'rb') as f:
            return f.read()

    log = (output('log.txt') or b'').decode('utf-16')
    print(log.lstrip('\ufeff'), end='')
    report = Report()
    check = report.check
    idle = case in ('done', 'attempted', 'off_card')
    check('reached the end', ce.finished)
    check('nothing left open', idle or not ce.handles)
    check('registry key removed and reader.dll unloaded', not registry and not reader)
    if idle:
        check('nothing created', not log and output('disk.bin') is None)
        return case, report.failed
    expected = bytearray(disk)
    for s in BAD_SECTORS if case == 'bad_sectors' else ():
        expected[s * SECTOR:(s + 1) * SECTOR] = b'\xff' * SECTOR
    has_disk = case not in ('no_disk', 'huge_disk', 'card_full', 'no_space', 'corrupted')
    check('disk.bin ' + ('correct' if has_disk else 'missing or wrong, as expected'), (output('disk.bin') == expected) == has_disk)
    check('disk.bin copied once', (case == 'disk_done') == ('already on the card' in log))
    has_chip = bool(driver_path) and case not in ('other_driver', 'no_reader', 'card_full', 'no_space')
    check('chip.bin ' + ('correct' if has_chip else 'missing or wrong, as expected'), (output('chip.bin') == chip) == has_chip)
    if has_chip:
        check('chip_spare.bin correct', output('chip_spare.bin') == b''.join(s + bytes([i not in BAD_CHIP]) for i, s in enumerate(spare)))
    if case not in ('no_reader', 'card_full'):
        check('driver.bin correct', output('driver.bin') == driver)
    if case not in ('no_inand', 'no_space', 'card_full'):
        check('iNAND files correct', all(output('iNAND/' + name) == data for name, data in second.items()) and
              os.path.isdir(card + '/Dump/iNAND/empty'))
    good = has_chip and case in ('normal', 'offset', 'no_inand', 'disk_done')
    check('done.txt ' + ('created' if good else 'not created, as expected'), (output('done.txt') is not None) == good)
    check('attempted.txt created', output('attempted.txt') is not None)
    return case, report.failed


def run(case, driver_path):
    """Keeps the output of each case together, since the cases run in parallel."""
    output = io.StringIO()
    with contextlib.redirect_stdout(output):
        result = simulate(case, driver_path)
    print(output.getvalue(), end='', flush=True)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--driver', help='driver.bin created by dump.exe')
    parser.add_argument('case', nargs='*', help=', '.join(CASES))
    options = parser.parse_args()
    if unknown := set(options.case) - set(CASES):
        parser.error('unknown case: ' + ', '.join(unknown))
    with multiprocessing.Pool() as pool:
        results = pool.starmap(run, [(case, options.driver) for case in options.case or CASES])
    failed = [case for case, count in results if count]
    print('\nFAILED: ' + ', '.join(failed) if failed else '\n%d cases passed' % len(results))
    sys.exit(bool(failed))
