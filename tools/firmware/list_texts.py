"""Lists the interface texts of LANG.DLL, with the number used by Manager.exe and the internal name.

usage: python tools/firmware/list_texts.py LANG.DLL [language]

language is a number: 0 internal names, 1 English (default), 5 Russian, 8 Portuguese, 9 Spanish, 10 German, 20 French.
The DLL runs on the Unicorn processor emulator, not on the PC. Requires: unicorn
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'simulator'))

from wince import WinCE

GET_TEXT, GET_COUNT = '?GetLangString@@YAPB_WW4ECAR_LANG@@K@Z', '?GetStringCount@@YAHXZ'


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    language = int(sys.argv[2]) if len(sys.argv) == 3 else 1
    ce = WinCE('.', '\\Manager.exe', AnyFunction())
    ce.stub('unused')
    ce.api['unused'] = ce.nothing
    dll = ce.load(sys.argv[1])
    if GET_TEXT not in dll.exports:
        sys.exit('GetLangString not found')
    ce.call(dll.entry, dll.base, 1, 0)

    def text(which, number):
        address = ce.call(dll.exports[GET_TEXT], which, number)
        return ce.text(address) if address else ''

    sys.stdout.reconfigure(encoding='utf-8')
    for number in range(ce.call(dll.exports[GET_COUNT])):
        print('%4d\t%s\t%s' % (number, text(0, number), text(language, number).replace('\r', '\\r').replace('\n', '\\n')))


class AnyFunction(dict):
    """LANG.DLL imports only startup functions of coredll.dll. All of them return 0."""
    def __missing__(self, ordinal):
        return 'unused'


if __name__ == '__main__':
    main()
