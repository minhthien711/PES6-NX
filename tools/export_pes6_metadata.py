"""Export private PES6 Windows registry metadata to Wine REGISTRY Version 2 format.

Reads only HKLM\\SOFTWARE\\WOW6432Node\\KONAMIPES6\\PES6 (32-bit view) on Windows.
Never prints secret values such as `code`. `installdir` is omitted because the
PES6-FEXTendo runtime synthesizes `C:\\PES6\\` inside the isolated Wine prefix.
"""

import argparse
import json
from pathlib import Path
import sys

SOURCE_KEY = r'SOFTWARE\WOW6432Node\KONAMIPES6\PES6'
LANG_VALUES = ('lang_e', 'lang_v', 'lang_g', 'lang_i', 'lang_s', 'lang_p')
STRING_VALUES = ('code',)


def quote_reg_sz(value):
    return ''.join(
        '\\\\' if c == '\\' else '\\"' if c == '"' else
        f'\\x{ord(c):04x}' if ord(c) < 32 or ord(c) > 126 else c
        for c in value
    )


def format_pes6_reg(string_values, dword_values):
    lines = ['WINE REGISTRY Version 2', '', r'[Software\\KONAMIPES6\\PES6]']
    for name, value in sorted(string_values.items()):
        lines.append(f'"{name}"="{quote_reg_sz(value)}"')
    for name, value in sorted(dword_values.items()):
        lines.append(f'"{name}"=dword:{value & 0xffffffff:08x}')
    return '\n'.join(lines) + '\n'


def read_windows_pes6_metadata():
    import winreg
    strings = {}
    dwords = {}
    with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, SOURCE_KEY, 0,
                        winreg.KEY_READ | winreg.KEY_WOW64_64KEY) as key:
        for name in STRING_VALUES:
            try:
                value, kind = winreg.QueryValueEx(key, name)
            except FileNotFoundError:
                continue
            if kind != winreg.REG_SZ or not value or '\0' in value:
                raise ValueError(f'Expected non-empty REG_SZ for {name}')
            strings[name] = value
        for name in LANG_VALUES:
            try:
                value, kind = winreg.QueryValueEx(key, name)
            except FileNotFoundError:
                continue
            if kind != winreg.REG_DWORD:
                raise ValueError(f'Expected REG_DWORD for {name}')
            dwords[name] = int(value)
    return strings, dwords


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True,
                        help='destination path for private pes6-install.reg (keep outside Git/releases)')
    args = parser.parse_args()
    if sys.platform != 'win32':
        sys.exit('export_pes6_metadata.py must run on Windows where PES6 is installed.')
    strings, dwords = read_windows_pes6_metadata()
    if not strings and not dwords:
        sys.exit(f'No PES6 registry values found under HKLM\\{SOURCE_KEY}')
    text = format_pes6_reg(strings, dwords)
    dest = args.output.resolve()
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_text(text, encoding='ascii', newline='\n')
    report = {
        'source': 'HKLM\\' + SOURCE_KEY,
        'destination': str(dest),
        'string_values': {k: {'type': 'REG_SZ', 'characters': len(v)} for k, v in sorted(strings.items())},
        'dword_values': {k: {'type': 'REG_DWORD', 'value': v} for k, v in sorted(dwords.items())},
        'contents_not_printed': True,
        'installdir': 'Handled by runtime as C:\\PES6\\, not copied from PC',
    }
    print(json.dumps(report, indent=2))
    return 0


if __name__ == '__main__':
    sys.exit(main())
