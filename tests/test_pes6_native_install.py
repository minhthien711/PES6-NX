import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest

from tools.build_pes6_nro import prepared_digest, relocate_native_runtime_roots
from tools.prepare_pes6_sources import CMAKE, FEATURE, HORIZON, INPUT_HASHES, PRODUCER_FEATURE_ROOT, PRODUCER_RUNTIME_ROOT, RUNTIME, stage


HARNESS = '''
#ifdef _WIN32
#define lstat stat
#endif
#include "fextendo_install_check.h"

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    char error[512];
    int ok = !strcmp(argv[1], "--prefix") ? fx_install_check(argv[2], error, sizeof(error))
                                        : fx_install_game(argv[2], error, sizeof(error));
    puts(ok ? "PES6 install check passed" : error);
    return !ok;
}
'''


def write_pe(path, machine=0x14C):
    header = bytearray(90)
    header[:2] = b'MZ'
    struct.pack_into('<I4x', header, 60, 64)
    header[64:68] = b'PE\0\0'
    struct.pack_into('<H', header, 68, machine)
    struct.pack_into('<H', header, 88, 0x010B)
    path.write_bytes(header)


def write_afs(path, variant=0, offset=16):
    path.write_bytes(struct.pack('<3sBIII', b'AFS', variant, 1, offset, 1) + b'\0')


class NativeInstallTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        upstream = os.environ.get('PES6_UPSTREAM_V042')
        compiler = os.environ.get('PES6_HOST_CC')
        compiled_checker = os.environ.get('PES6_NATIVE_TEST_EXE')
        if not upstream or not (compiler or compiled_checker):
            raise unittest.SkipTest('set PES6_UPSTREAM_V042 and PES6_HOST_CC or PES6_NATIVE_TEST_EXE')
        cls.scratch = Path(cls.enterClassContext(tempfile.TemporaryDirectory()))
        cls.upstream = Path(upstream)
        cls.overlay = cls.scratch / 'overlay'
        stage(cls.upstream, cls.overlay)
        if compiled_checker:
            cls.executable = Path(compiled_checker).resolve(strict=True)
            return
        source = cls.scratch / 'install_check.c'
        source.write_text(HARNESS, encoding='ascii')
        cls.executable = cls.scratch / ('install_check.exe' if os.name == 'nt' else 'install_check')
        command = [compiler]
        if Path(compiler).stem.lower() == 'zig':
            command.append('cc')
        subprocess.run(command + ['-Wall', '-Wextra', '-Werror', '-I', str(cls.overlay / FEATURE),
                                   str(source), '-o', str(cls.executable)], check=True)

    def setUp(self):
        self.prefix = Path(self.enterContext(tempfile.TemporaryDirectory(dir=self.scratch)))
        self.game = self.prefix / 'drive_c' / 'PES6'
        self.data = self.game / 'dat'
        self.data.mkdir(parents=True)
        write_pe(self.game / 'pes6.exe')
        for name in ('0_sound.afs', '0_text.afs', 'e_text.afs'):
            write_afs(self.data / name)
        write_afs(self.data / 'e_sound_V.afs', variant=3)

    def run_checker(self, argument, path):
        return subprocess.run([str(self.executable), argument, str(path)],
                              text=True, capture_output=True, timeout=15)

    def test_reads_pes6_prefix_and_afs03_commentary(self):
        result = self.run_checker('--prefix', self.prefix)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_rejects_missing_common_archive(self):
        (self.data / '0_text.afs').unlink()
        result = self.run_checker('--game', self.game)
        self.assertEqual(result.returncode, 1)
        self.assertIn('Missing dat/0_text.afs', result.stdout)

    def test_rejects_unsupported_pe_architecture(self):
        write_pe(self.game / 'pes6.exe', machine=0x8664)
        result = self.run_checker('--game', self.game)
        self.assertEqual(result.returncode, 1)
        self.assertIn('32-bit Windows executable', result.stdout)

    def test_rejects_afs_entry_outside_the_file(self):
        write_afs(self.data / 'e_sound_V.afs', variant=3, offset=2000)
        result = self.run_checker('--game', self.game)
        self.assertEqual(result.returncode, 1)
        self.assertIn('Unreadable or incomplete dat/e_sound_V.afs', result.stdout)

    def test_generated_launch_paths_and_guards(self):
        metadata = json.loads((self.overlay / 'overlay.json').read_text())
        self.assertFalse(metadata['built'])
        self.assertEqual(metadata['nro_target'], '/switch/pes6-switch/pes6-switch.nro')
        runtime = (self.overlay / RUNTIME).read_text(encoding='utf-8')
        self.assertIn('#define WINE_ROOT "sdmc:/switch/pes6-switch"', runtime)
        self.assertIn('#define DEFAULT_TARGET WINE_DRIVE_C "/PES6/pes6.exe"', runtime)
        self.assertIn('wine_nx_pes13_registry_enabled = !guest_tests;', runtime)
        self.assertNotIn('ready=fx_apply_preset', runtime)
        self.assertNotIn('/switch/pes13-fex', runtime)
        self.assertNotIn('drive_c/PES13', runtime)
        self.assertNotIn('Pro Evolution Soccer 2013/settings.dat', runtime)
        self.assertNotIn('fx_apply_preset(', runtime)
        self.assertNotIn('fx_apply_renderer(', runtime)
        self.assertNotIn('pes13_graphics_environment(', runtime)
        self.assertNotIn('/switch/pes13-fex', (self.overlay / HORIZON).read_text(encoding='utf-8'))
        checker = (self.overlay / FEATURE / 'fextendo_runtime_fixer.h').read_text(encoding='utf-8')
        self.assertNotIn('switch/pes13-fex', checker)
        self.assertNotIn('fxr_stage(', checker)
        self.assertNotIn('mkdir(', checker)
        install = (self.overlay / FEATURE / 'fextendo_install_check.h').read_text(encoding='utf-8')
        self.assertIn('Copy switch/pes6-switch to the SD root', install)

    def test_rejects_modified_upstream_without_creating_output(self):
        modified = self.prefix / 'wrong-upstream'
        path = modified / RUNTIME
        path.parent.mkdir(parents=True)
        shutil.copyfile(self.upstream / RUNTIME, path)
        with path.open('ab') as file:
            file.write(b'\n')
        target = self.prefix / 'output'
        with self.assertRaisesRegex(ValueError, 'fingerprint mismatch'):
            stage(modified, target)
        self.assertFalse(target.exists())

    def test_prepared_build_paths_may_relocate_without_loose_fingerprints(self):
        for path, original, relocated in (
            (RUNTIME, PRODUCER_RUNTIME_ROOT, '/local/test/r6/approved/source/src/runtime'),
            (CMAKE, PRODUCER_FEATURE_ROOT, '/local/test/v042/feature/src/runtime'),
        ):
            with self.subTest(path=path):
                payload = (self.upstream / path).read_bytes().replace(original.encode(), relocated.encode())
                self.assertEqual(prepared_digest(path, payload), INPUT_HASHES[path])
                self.assertNotEqual(prepared_digest(path, payload + b'\n'), INPUT_HASHES[path])

    def test_native_font_and_registry_paths_relocate_without_renaming_other_literals(self):
        native = self.prefix / 'native-source'
        native.mkdir()
        font = native / 'font.c'
        registry = native / 'registry.h'
        font.write_bytes(rb'"sdmc:/switch/pes13-nx/drive_c/windows/fonts" "Z:\\switch\\pes13-nx\\share"')
        registry.write_bytes(b'"sdmc:/switch/pes13-fex/" "pes13_registry_symbol"')
        changes = relocate_native_runtime_roots(self.prefix)
        self.assertEqual(set(changes), {'native-source/font.c', 'native-source/registry.h'})
        self.assertIn(b'sdmc:/switch/pes6-switch/drive_c/windows/fonts', font.read_bytes())
        self.assertIn(rb'Z:\\switch\\pes6-switch\\share', font.read_bytes())
        self.assertIn(b'sdmc:/switch/pes6-switch/', registry.read_bytes())
        self.assertIn(b'pes13_registry_symbol', registry.read_bytes())
        self.assertEqual(relocate_native_runtime_roots(self.prefix), {})

    def test_checks_owner_install_when_available(self):
        path = os.environ.get('PES6_GAME_FOLDER')
        if not path:
            self.skipTest('set PES6_GAME_FOLDER to check the owner-provided game directory')
        result = self.run_checker('--game', path)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
