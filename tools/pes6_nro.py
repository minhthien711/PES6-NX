"""Validate the native target and NACP identity before staging a PES6 NRO."""

import struct

if __package__:
    from .pes6_preflight import GAME_EXE, GUEST_CWD, SD_ROOT
else:
    from pes6_preflight import GAME_EXE, GUEST_CWD, SD_ROOT


TITLE = 'Pro Evolution Soccer 6'
VERSION = '0.1.0'


def inspect_nro(data, expected_version=VERSION):
    if len(data) < 0x80 or data[0x10:0x14] != b'NRO0':
        raise ValueError('Invalid PES6 NRO header.')
    executable_size = struct.unpack_from('<I', data, 0x18)[0]
    if executable_size < 0x80 or executable_size + 56 > len(data):
        raise ValueError('Missing or truncated NRO asset header.')
    target = f'sdmc:{SD_ROOT}/drive_c/{GUEST_CWD.name}/{GAME_EXE}'.encode('ascii') + b'\0'
    executable = data[:executable_size]
    legacy_roots = (b'/switch/pes13-fex', b'/switch/pes13-nx', b'\\switch\\pes13-fex', b'\\switch\\pes13-nx')
    if target not in executable or any(root in executable for root in legacy_roots):
        raise ValueError('NRO does not have an independent PES6 launch target.')
    magic, asset_version, icon, icon_size, nacp, nacp_size, romfs, romfs_size = struct.unpack_from(
        '<4sI6Q', data, executable_size)
    if magic != b'ASET' or asset_version or nacp_size != 0x4000:
        raise ValueError('Invalid or missing NRO NACP metadata.')
    sections = sorted((start, start + size) for start, size in
                      ((icon, icon_size), (nacp, nacp_size), (romfs, romfs_size)) if size)
    if any(start < 56 or executable_size + end > len(data) for start, end in sections):
        raise ValueError('NRO asset extends outside the file.')
    if any(a[1] > b[0] for a, b in zip(sections, sections[1:])):
        raise ValueError('Overlapping NRO assets.')
    metadata = data[executable_size + nacp:executable_size + nacp + nacp_size]
    if (metadata[:0x200].split(b'\0', 1)[0] != TITLE.encode('ascii')
            or metadata[0x3060:0x3070].split(b'\0', 1)[0] != expected_version.encode('ascii')):
        raise ValueError('NRO title or version does not match this PES6 build.')
    return {'name': TITLE, 'version': expected_version, 'executable_bytes': executable_size,
            'has_icon': bool(icon_size)}
