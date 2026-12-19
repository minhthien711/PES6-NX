import struct
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from tools.pes6_preflight import inspect_pe, preflight


def sample_pe():
    data = bytearray(0x200)
    data[:2] = b'MZ'
    struct.pack_into('<I', data, 0x3C, 0x40)
    data[0x40:0x44] = b'PE\0\0'
    struct.pack_into('<H', data, 0x44, 0x014C)
    struct.pack_into('<H', data, 0x54, 0xE0)
    struct.pack_into('<H', data, 0x58, 0x010B)
    struct.pack_into('<I', data, 0x58 + 60, len(data))
    struct.pack_into('<I', data, 0x58 + 92, 16)
    # Put the descriptor/name in mapped header space so no sections are needed.
    struct.pack_into('<II', data, 0x58 + 96 + 8, 0x140, 40)
    struct.pack_into('<I', data, 0x140 + 12, 0x170)
    data[0x170:0x179] = b'D3D8.DLL\0'
    return data


class PreflightTests(unittest.TestCase):
    def test_minimal_install_reports_import_and_isolated_paths(self):
        with TemporaryDirectory(prefix='PES6 install ') as directory:
            root = Path(directory)
            (root / 'pes6.exe').write_bytes(sample_pe())
            (root / 'dat').mkdir()
            (root / 'dat' / 'test.AFS').touch()

            report = preflight(root)

        self.assertTrue(report['static_preflight_passed'])
        self.assertEqual(report['executables']['pes6.exe']['imports'], ['d3d8.dll'])
        self.assertNotIn('settings.exe', report['executables'])
        self.assertEqual(report['proposed_switch_layout']['guest_exe'], r'C:\PES6\pes6.exe')
        self.assertEqual(report['proposed_switch_layout']['nro'], '/switch/pes6-switch/pes6-switch.nro')

    def test_empty_directory_reports_two_missing_inputs(self):
        with TemporaryDirectory() as directory:
            report = preflight(Path(directory))

        self.assertFalse(report['static_preflight_passed'])
        self.assertTrue(report['errors'][0].startswith('pes6.exe:'))
        self.assertEqual(report['errors'][1], 'dat/: no AFS archives found')

    def test_truncated_image_is_rejected(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / 'pes6.exe'
            path.write_bytes(sample_pe()[:0x100])
            with self.assertRaisesRegex(ValueError, 'truncated PE headers'):
                inspect_pe(path)

    def test_non_x86_image_is_rejected(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / 'pes6.exe'
            data = sample_pe()
            struct.pack_into('<H', data, 0x44, 0x8664)
            struct.pack_into('<H', data, 0x58, 0x020B)
            path.write_bytes(data)
            with self.assertRaisesRegex(ValueError, 'expected x86 PE32'):
                inspect_pe(path)
