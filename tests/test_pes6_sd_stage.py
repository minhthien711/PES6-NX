from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import tempfile
import unittest

from tools.pes6_nro import TITLE, VERSION, inspect_nro
from tools.pes6_runtime import catalog_identity, runtime_inventory
from tools.stage_pes6_sd import load_local_build, stage_sd


def fake_test_nro(path=b'sdmc:/switch/pes6-switch/drive_c/PES6/pes6.exe\0', title=TITLE):
    code = bytearray(0x100)
    code[0x10:0x14] = b'NRO0'
    struct.pack_into('<I', code, 0x18, len(code))
    code[0x80:0x80 + len(path)] = path
    nacp = bytearray(0x4000)
    nacp[:len(title)] = title.encode('ascii')
    nacp[0x3060:0x3060 + len(VERSION)] = VERSION.encode('ascii')
    return bytes(code) + struct.pack('<4sI6Q', b'ASET', 0, 0, 0, 56, len(nacp), 0, 0) + bytes(nacp)


class NroReceiptTests(unittest.TestCase):
    def test_accepts_pes6_target_and_metadata_in_fixture(self):
        self.assertEqual(inspect_nro(fake_test_nro())['name'], TITLE)

    def test_rejects_legacy_target_and_wrong_title(self):
        with self.assertRaisesRegex(ValueError, 'independent PES6 launch target'):
            inspect_nro(fake_test_nro(b'sdmc:/switch/pes13-fex/drive_c/PES13/pes2013.exe\0'))
        with self.assertRaisesRegex(ValueError, 'title or version'):
            inspect_nro(fake_test_nro(title='PES13-FEXTendo'))

    def test_rejects_target_found_only_in_asset_data(self):
        blob = fake_test_nro(b'fake\0') + b'sdmc:/switch/pes6-switch/drive_c/PES6/pes6.exe\0'
        with self.assertRaisesRegex(ValueError, 'independent PES6 launch target'):
            inspect_nro(blob)

    def test_rejects_build_with_mismatched_catalog_or_binary_hash(self):
        build = Path(self.enterContext(tempfile.TemporaryDirectory()))
        nro = fake_test_nro()
        (build / 'pes6-switch.nro').write_bytes(nro)
        receipt = {'nro': 'pes6-switch.nro', 'sha256': sha256(nro).hexdigest(), 'runtime_catalog_id': 'A'}
        (build / 'build.json').write_text(json.dumps(receipt), encoding='utf-8')
        self.assertEqual(load_local_build(build, 'A')[0], nro)
        with self.assertRaisesRegex(ValueError, 'runtime catalog'):
            load_local_build(build, 'B')
        (build / 'pes6-switch.nro').write_bytes(nro[:-1])
        with self.assertRaisesRegex(ValueError, 'SHA-256'):
            load_local_build(build, 'A')


class OfficialSdStagingTests(unittest.TestCase):
    def test_verified_control_stages_separate_runtime_and_empty_game_directory(self):
        value = os.environ.get('PES6_CONTROL_V042')
        if not value:
            self.skipTest('set PES6_CONTROL_V042 for the real release staging check')
        control = Path(value)
        output = Path(self.enterContext(tempfile.TemporaryDirectory())) / 'sd'
        report = stage_sd(control, output)
        root = output / 'switch/pes6-switch'
        files, _ = runtime_inventory(control)
        self.assertEqual(report['runtime_catalog_id'], catalog_identity(files))
        # C27/C32 made four launcher art assets and libwow64fex.dll optional.
        self.assertEqual(report['files_verified'], 212)
        self.assertIsNone(report['nro'])
        self.assertTrue((root / 'drive_c/windows/syswow64/d3d8.dll').is_file())
        self.assertTrue((root / 'drive_c/windows/syswow64/winenxaudio.drv').is_file())
        self.assertTrue((root / 'drive_c/PES6/dat').is_dir())
        self.assertTrue((root / 'drive_c/users/steamuser/Documents').is_dir())
        self.assertFalse((root / 'drive_c/PES6/pes6.exe').exists())
        self.assertFalse((root / 'drive_c/PES13').exists())
        self.assertFalse((root / 'launcher/presets').exists())
        self.assertFalse((root / 'launcher/renderers').exists())
        self.assertFalse((root / 'launcher/background.rgba').exists())
        self.assertFalse((root / 'drive_c/windows/system32/libwow64fex.dll').exists())
        self.assertFalse((root / 'pes13-fex.nro').exists())
        self.assertTrue((output / 'licenses').is_dir())
        with self.assertRaisesRegex(ValueError, 'independent PES6 launch target'):
            inspect_nro((control / 'switch/pes13-fex/pes13-fex.nro').read_bytes())
