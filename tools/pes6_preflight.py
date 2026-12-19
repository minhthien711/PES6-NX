"""Inspect a Windows PES6 install and print its proposed Switch paths as JSON."""

import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath, PureWindowsPath
import struct
import sys


SD_ROOT = PurePosixPath('/switch/pes6-switch')
GUEST_CWD = PureWindowsPath('C:/PES6')
NRO_NAME = 'pes6-switch.nro'
GAME_EXE = 'pes6.exe'
SETTINGS_EXE = 'settings.exe'


def inspect_pe(path):
    data = path.read_bytes()
    if len(data) < 64 or data[:2] != b'MZ':
        raise ValueError('missing DOS header')
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    if pe + 24 > len(data) or data[pe:pe + 4] != b'PE\0\0':
        raise ValueError('missing PE signature')
    machine, section_count = struct.unpack_from('<HH', data, pe + 4)
    optional_size = struct.unpack_from('<H', data, pe + 20)[0]
    optional = pe + 24
    section_table = optional + optional_size
    if optional_size < 96 or section_table + section_count * 40 > len(data):
        raise ValueError('truncated PE headers')
    magic = struct.unpack_from('<H', data, optional)[0]
    if (machine, magic) != (0x014C, 0x010B):
        raise ValueError(f'expected x86 PE32, found machine 0x{machine:04x}, magic 0x{magic:04x}')

    image_base = struct.unpack_from('<I', data, optional + 28)[0]
    header_size = struct.unpack_from('<I', data, optional + 60)[0]
    directory_count = struct.unpack_from('<I', data, optional + 92)[0]
    sections = [struct.unpack_from('<III', data, entry + 12)
                for entry in range(section_table, section_table + section_count * 40, 40)]

    def file_span(rva):
        if 0 < rva < min(header_size, len(data)):
            return rva, min(header_size, len(data))
        for address, size, offset in sections:
            if address <= rva < address + size:
                start = offset + rva - address
                end = min(offset + size, len(data))
                if start < end:
                    return start, end
        raise ValueError(f'unmapped file RVA 0x{rva:x}')

    def read_imports(index, descriptor_size, name_offset):
        directory = optional + 96 + 8 * index
        if index >= directory_count:
            return []
        if directory + 8 > section_table:
            raise ValueError('truncated data directories')
        rva, size = struct.unpack_from('<II', data, directory)
        if not rva:
            return []
        start, end = file_span(rva)
        modules = set()
        for offset in range(start, min(end, start + size) - descriptor_size + 1, descriptor_size):
            descriptor = data[offset:offset + descriptor_size]
            if not any(descriptor):
                return sorted(modules)
            name_rva = struct.unpack_from('<I', descriptor, name_offset)[0]
            if index == 13 and not (descriptor[0] & 1):
                name_rva -= image_base
            name, limit = file_span(name_rva)
            terminator = data.find(b'\0', name, min(limit, name + 256))
            if terminator <= name:
                raise ValueError('invalid import module name')
            modules.add(data[name:terminator].decode('ascii').lower())
        raise ValueError('unterminated import descriptors')

    return {
        'architecture': 'x86 PE32',
        'size': len(data),
        'sha256': hashlib.sha256(data).hexdigest(),
        'imports': read_imports(1, 20, 12),
        'delay_imports': read_imports(13, 32, 4),
    }


def preflight(root):
    executables = {}
    errors = []
    for name in (GAME_EXE, SETTINGS_EXE):
        path = root / name
        if name == SETTINGS_EXE and not path.exists():
            continue
        try:
            executables[name] = inspect_pe(path)
        except (OSError, ValueError) as exc:
            reason = exc.strerror if isinstance(exc, OSError) else str(exc)
            errors.append(f'{name}: {reason}')

    data_path = root / 'dat'
    archives = sorted(p.name for p in data_path.iterdir()
                      if p.is_file() and p.suffix.lower() == '.afs') if data_path.is_dir() else []
    if not archives:
        errors.append('dat/: no AFS archives found')

    return {
        'static_preflight_passed': not errors,
        'errors': errors,
        'executables': executables,
        'data_archives': archives,
        'kitserver_present': (root / 'kitserver').is_dir(),
        'local_graphics_dlls': [rel for rel in ('d3d8.dll', 'd3d9.dll', 'kitserver/d3d8.dll',
                                               'kitserver/d3d9.dll') if (root / rel).is_file()],
        'proposed_switch_layout': {
            'nro': str(SD_ROOT / NRO_NAME),
            'game_dir': str(SD_ROOT / 'drive_c' / GUEST_CWD.name),
            'wine_prefix_dir': str(SD_ROOT),
            'guest_cwd': str(GUEST_CWD),
            'guest_exe': str(GUEST_CWD / GAME_EXE),
        },
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game_folder', type=Path, help='directory that contains pes6.exe')
    args = parser.parse_args()
    if not args.game_folder.is_dir():
        parser.error('game_folder must be an existing directory')
    try:
        report = preflight(args.game_folder)
    except OSError as exc:
        print(f'Could not inspect game folder: {exc.strerror}', file=sys.stderr)
        return 1
    print(json.dumps(report, indent=2))
    return 0 if report['static_preflight_passed'] else 1


if __name__ == '__main__':
    sys.exit(main())
