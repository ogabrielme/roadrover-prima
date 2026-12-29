"""A partial Windows CE for running the ARM tools of this repository on a PC, on the Unicorn processor emulator.

It implements only the functions the tools use. Any other call, and any write outside the simulated SD card, stops the run.
Used by the simulate.py script of each tool. Requires: unicorn
"""
import os
import re
import struct
import traceback

from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_ARM, Uc
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
                               UC_ARM_REG_SP, UC_CPU_ARM_1136)

ARGUMENTS = UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3
STUBS, HEAP, STACK = 0x0F000000, 0x20000000, 0x30000000
STACK_TOP = STACK + 0x1F0000
RETURN = STUBS + 0xFFF0         # the address that ends a call made by the simulator
BX_LR = b'\x1e\xff\x2f\xe1'

INVALID = 0xFFFFFFFF
GENERIC_READ, GENERIC_WRITE = 0x80000000, 0x40000000
CARD = '\\Storage Card'


class Object:
    """Anything behind a handle."""
    def __init__(self, **values):
        self.__dict__.update(values)


class Jump:
    """Returned by a function that continues in emulated code, which then returns to the caller."""
    def __init__(self, address, *arguments):
        self.address, self.arguments = address, arguments


class Module:
    def __init__(self, base, entry, exports):
        self.base, self.entry, self.exports = base, entry, exports


def ordinals(path):
    """Reads the 'name @number' lines of a .def file."""
    with open(path, encoding='ascii') as f:
        return {int(n): name for name, n in re.findall(r'^\s+(\w+)\s+@(\d+)', f.read(), re.M)}


class WinCE:
    def __init__(self, card, program, ordinal_names=None):
        self.uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        self.uc.ctl_set_cpu_model(UC_CPU_ARM_1136)
        for address, size in ((STUBS, 0x10000), (HEAP, 0x1000000), (STACK, 0x200000)):
            self.uc.mem_map(address, size)
        self.uc.mem_write(STUBS, BX_LR * 0x4000)
        self.uc.hook_add(UC_HOOK_CODE, self._called, begin=STUBS, end=STUBS + 0xFFFF)
        self.program = program
        self.ordinal_names = {} if ordinal_names is None else ordinal_names
        self.drives = {CARD: card}      # Windows CE folder: folder on the PC
        self.stubs, self.names, self.api = {}, {}, {}
        self.handles, self.next_handle, self.heap = {}, 0x100, HEAP
        self.error, self.ticks, self.sleeps, self.sleep_limit = 0, 7000, 0, None
        self.finished, self.failure = False, None

    # ---- memory

    def read(self, address, count):
        return bytes(self.uc.mem_read(address, count)) if count else b''

    def write(self, address, data):
        if data:
            self.uc.mem_write(address, bytes(data))

    def u16(self, address):
        return struct.unpack('<H', self.read(address, 2))[0]

    def u32(self, address):
        return struct.unpack('<I', self.read(address, 4))[0]

    def put32(self, address, value):
        self.write(address, struct.pack('<I', value & 0xFFFFFFFF))

    def text(self, address):
        s = b''
        while (c := self.read(address + len(s), 2)) != b'\0\0':
            s += c
        return s.decode('utf-16le')

    def put_text(self, address, s):
        self.write(address, (s + '\0').encode('utf-16le'))

    def ascii(self, address):
        s = b''
        while (c := self.read(address + len(s), 1)) != b'\0':
            s += c
        return s.decode('ascii')

    def allocate(self, data):
        """Reserves memory for a size, a text or bytes, and returns its address."""
        if isinstance(data, str):
            data = (data + '\0').encode('utf-16le')
        elif isinstance(data, int):
            data = bytes(data)
        address, self.heap = self.heap, self.heap + (len(data) + 31 & ~15)
        self.write(address, data)
        return address

    # ---- programs

    def stub(self, name):
        if name not in self.stubs:
            self.stubs[name] = address = STUBS + 4 * len(self.stubs)
            self.names[address] = name
        return self.stubs[name]

    def load(self, path, base=None):
        """Loads an executable or a DLL, at its own address or relocated to base."""
        with open(path, 'rb') as f:
            exe = f.read()
        u16, u32 = (lambda o: struct.unpack_from('<H', exe, o)[0]), (lambda o: struct.unpack_from('<I', exe, o)[0])
        pe = u32(60)
        optional = pe + 24
        own_base, size = u32(optional + 28), u32(optional + 56)
        directory = lambda i: (u32(optional + 96 + 8 * i), u32(optional + 100 + 8 * i))
        base = base or own_base
        self.uc.mem_map(base, size + 0xFFFF & ~0xFFFF)
        for i in range(u16(pe + 6)):
            in_memory, address, in_file, start = struct.unpack_from('<4I', exe, optional + u16(pe + 20) + 40 * i + 8)
            self.write(base + address, exe[start:start + min(in_file, in_memory)])
        if base != own_base:
            self._relocate(base, base - own_base, *directory(5))
        address = directory(1)[0]
        while address and self.u32(base + address + 12):
            names, _, _, _, slots = struct.unpack('<5I', self.read(base + address, 20))
            names, slots, address = base + (names or slots), base + slots, address + 20
            while entry := self.u32(names):
                self.put32(slots, self.stub(self.ordinal_names[entry & 0xFFFF] if entry >> 31 else self.ascii(base + entry + 2)))
                names, slots = names + 4, slots + 4
        exports, address = {}, directory(0)[0]
        if address:
            count, functions, names, numbers = struct.unpack('<4I', self.read(base + address + 24, 16))
            for i in range(count):
                function = self.u32(base + functions + 4 * self.u16(base + numbers + 2 * i))
                exports[self.ascii(base + self.u32(base + names + 4 * i))] = base + function
        return Module(base, base + u32(optional + 16), exports)

    def _relocate(self, base, delta, address, size):
        assert size, 'the module has no relocations'
        end = address + size
        while address < end and self.u32(base + address + 4):
            page, block = struct.unpack('<2I', self.read(base + address, 8))
            for i in range((block - 8) // 2):
                entry = self.u16(base + address + 8 + 2 * i)
                assert entry >> 12 in (0, 3), 'unknown relocation type'
                if entry >> 12 == 3:
                    place = base + page + (entry & 0xFFF)
                    self.put32(place, self.u32(place) + delta)
            address += block

    def call(self, address, *arguments):
        """Calls a function and returns its result."""
        for register, value in zip(ARGUMENTS, arguments):
            self.uc.reg_write(register, value & 0xFFFFFFFF)
        self.uc.reg_write(UC_ARM_REG_SP, STACK_TOP)
        self.write(STACK_TOP, struct.pack('<%dI' % len(arguments[4:]), *(v & 0xFFFFFFFF for v in arguments[4:])))
        self.uc.reg_write(UC_ARM_REG_LR, RETURN)
        self.uc.emu_start(address, RETURN)
        if self.failure:
            raise RuntimeError(self.failure)
        return self.uc.reg_read(UC_ARM_REG_R0)

    def _called(self, uc, address, size, _):
        name = self.names.get(address)
        stack = struct.unpack('<8I', self.read(uc.reg_read(UC_ARM_REG_SP), 32))
        try:
            function = self.api.get(name) or getattr(self, 'api_' + str(name))
            result = function([uc.reg_read(r) for r in ARGUMENTS] + list(stack))
        except Exception:
            self.failure = 'in %s:\n%s' % (name, traceback.format_exc())
            uc.emu_stop()
            return
        if isinstance(result, Jump):
            for register, value in zip(ARGUMENTS, result.arguments):
                uc.reg_write(register, value)
            uc.reg_write(UC_ARM_REG_PC, result.address)
        else:
            uc.reg_write(UC_ARM_REG_R0, (result or 0) & 0xFFFFFFFF)

    def stop(self):
        self.finished = True
        self.uc.emu_stop()

    # ---- helpers for the functions below

    def new(self, **values):
        self.next_handle += 4
        self.handles[self.next_handle] = Object(**values)
        return self.next_handle

    def fail(self, error, result=0):
        self.error = error
        return result

    def path(self, name):
        for drive, folder in self.drives.items():
            if name.lower() == drive.lower() or name.lower().startswith(drive.lower() + '\\'):
                return folder + name[len(drive):].replace('\\', '/')
        return None

    def writable(self, name):
        assert name.startswith(CARD + '\\'), 'write outside the card: ' + name
        return self.path(name)

    def format(self, how, following):
        def one(m):
            if m[2] == '%':
                return '%'
            value = following()
            if m[2] == 's':
                return self.text(value)
            if m[2] == 'd' and value >> 31:
                value -= 1 << 32
            return ('%' + m[1] + m[2].replace('u', 'd')) % value
        s = re.sub(r'%(0?\d*)([dusxX%])', one, self.text(how))
        assert len(s) < 1024, 'text too long for wsprintfW'
        return s

    # ---- C library

    def api_memcpy(self, a):
        self.write(a[0], self.read(a[1], a[2]))
        return a[0]

    api_memmove = api_memcpy

    def api_memset(self, a):
        self.write(a[0], bytes([a[1] & 255]) * a[2])
        return a[0]

    def api_wcslen(self, a):
        return len(self.text(a[0]))

    def api_malloc(self, a):
        return self.allocate(a[0])

    def api_realloc(self, a):
        return self.allocate(a[1])

    def nothing(self, a):
        return 0

    def success(self, a):
        return self.fail(0, 1)

    api_free = api__fpreset = api__fcloseall = api_fflush = api__getstdfilex = nothing

    # ---- text

    def api_lstrcmpW(self, a):
        x, y = self.text(a[0]), self.text(a[1])
        return (x > y) - (x < y)

    def api_lstrcmpiW(self, a):
        x, y = self.text(a[0]).lower(), self.text(a[1]).lower()
        return (x > y) - (x < y)

    def api_wcscpy(self, a):
        self.put_text(a[0], self.text(a[1]))
        return a[0]

    api_lstrcpyW = api_wcscpy

    def api_wsprintfW(self, a):
        s = self.format(a[1], iter(a[2:]).__next__)
        self.put_text(a[0], s)
        return len(s)

    def api_wvsprintfW(self, a):
        s = self.format(a[1], (self.u32(address) for address in range(a[2], a[2] + 400, 4)).__next__)
        self.put_text(a[0], s)
        return len(s)

    # ---- windows: nothing is drawn

    api_RegisterClassW = api_InvalidateRect = api_SetWindowPos = api_UpdateWindow = api_SetForegroundWindow = success
    api_GetClientRect = api_ReleaseDC = success
    api_PeekMessageW = nothing

    def api_CreateWindowExW(self, a):
        return 0x77

    def api_GetSystemMetrics(self, a):
        return {0: 800, 1: 480}[a[0]]

    def api_GetMessageW(self, a):
        """The message loop is the last thing the tools run."""
        self.stop()
        return 0

    # ---- system

    api_CreateMutexW = api_VirtualProtect = success
    api_InitializeCriticalSection = api_EnterCriticalSection = api_LeaveCriticalSection = nothing

    def api_IsBadReadPtr(self, a):
        try:
            self.read(a[0], a[1])
            return 0
        except Exception:
            return 1

    def api_GetLastError(self, a):
        return self.error

    def api_SetLastError(self, a):
        self.error = a[0]

    def api_GetModuleFileNameW(self, a):
        self.put_text(a[1], self.program)
        return len(self.program)

    def api_GetTickCount(self, a):
        self.ticks += 1
        return self.ticks

    def api_Sleep(self, a):
        self.ticks += a[0]
        self.sleeps += 1
        if self.sleeps == self.sleep_limit:
            self.stop()

    def api_GetLocalTime(self, a):
        self.write(a[0], struct.pack('<8H', 2026, 1, 4, 1, 12, 34, 56, 0))

    def api_TerminateProcess(self, a):
        self.stop()

    def api_LocalAlloc(self, a):
        return self.allocate(a[1])

    api_LocalFree = nothing

    # ---- files

    def api_CreateDirectoryW(self, a):
        os.makedirs(self.writable(self.text(a[0])), exist_ok=True)
        return 1

    def api_GetFileAttributesW(self, a):
        path = self.path(self.text(a[0]))
        if not path or not os.path.exists(path):
            return self.fail(2, INVALID)
        return 0x10 if os.path.isdir(path) else 0x20

    def api_GetDiskFreeSpaceExW(self, a):
        path = self.path(self.text(a[0]))
        if not path or not os.path.isdir(path):
            return self.fail(3)
        for address, megabytes in zip(a[1:4], (1700, 1900, 1700)):
            self.write(address, struct.pack('<Q', megabytes << 20))
        return 1

    def api_CreateFileW(self, a):
        name = self.text(a[0])
        path = self.writable(name) if a[1] & GENERIC_WRITE else self.path(name)
        found = path and os.path.isfile(path)
        if a[4] == 3 and not found:
            return self.fail(2, INVALID)
        mode = 'wb+' if a[4] == 2 or not found else 'rb+' if a[1] & GENERIC_WRITE else 'rb'
        return self.new(name=name, file=open(path, mode))

    def api_CloseHandle(self, a):
        o = self.handles.pop(a[0])
        if hasattr(o, 'file'):
            o.file.close()
        return 1

    def api_GetFileSize(self, a):
        return os.fstat(self.handles[a[0]].file.fileno()).st_size

    def api_SetFilePointer(self, a):
        self.handles[a[0]].file.seek(a[1], a[3])
        return 0

    def api_ReadFile(self, a):
        data = self.handles[a[0]].file.read(a[2])
        self.write(a[1], data)
        self.put32(a[3], len(data))
        return 1

    def api_WriteFile(self, a):
        o = self.handles[a[0]]
        o.file.write(self.read(a[1], a[2]))
        o.file.flush()
        self.put32(a[3], a[2])
        return 1

    def api_FlushFileBuffers(self, a):
        self.handles[a[0]].file.flush()
        return 1

    def api_CopyFileW(self, a):
        with open(self.path(self.text(a[0])), 'rb') as f, open(self.writable(self.text(a[1])), 'wb') as g:
            g.write(f.read())
        return 1

    def entries(self, folder):
        """The files of a folder, as (name, attributes, size). The root holds the drives."""
        if folder == '':
            return [(d[1:], 0x110 if d == CARD else 0x10, 0) for d in self.drives]
        path = self.path(folder)
        if not path or not os.path.isdir(path):
            return None
        full = [(name, path + '/' + name) for name in sorted(os.listdir(path))]
        return [(name, 0x10, 0) if os.path.isdir(p) else (name, 0x20, os.path.getsize(p)) for name, p in full]

    def _found(self, search, address):
        """WIN32_FIND_DATAW of Windows CE: attributes, 3 times, size (high, low), object id, name."""
        name, attributes, size = search.entries.pop(0)
        self.write(address, struct.pack('<I24xIII', attributes, 0, size, 0))
        self.put_text(address + 40, name)

    def api_FindFirstFileW(self, a):
        name = self.text(a[0])
        assert name.endswith('\\*'), name
        entries = self.entries(name[:-2])
        if not entries:
            return self.fail(3 if entries is None else 18, INVALID)
        handle = self.new(entries=entries)
        self._found(self.handles[handle], a[1])
        return handle

    def api_FindNextFileW(self, a):
        search = self.handles[a[0]]
        if not search.entries:
            return self.fail(18)
        self._found(search, a[1])
        return 1

    def api_FindClose(self, a):
        del self.handles[a[0]]
        return 1


class Report:
    """Prints each check and keeps the result."""
    def __init__(self):
        self.failed = 0

    def check(self, what, passed):
        print('ok  ' if passed else 'FAIL', what)
        self.failed += not passed
