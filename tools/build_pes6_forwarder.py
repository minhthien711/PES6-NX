"""Build the independent PES6-FEXTendo HOME forwarder NSP (32-bit no-alias + fxtauto-v1).

Compiles the pinned forwarder NSO and hacbrewpack in WSL/Linux with devkitPro,
generates an independent Title ID and minimal original icon, and packs
PES6-FEXTendo.nsp targeting /switch/pes6-fex/pes6-fex.nro. Local packing keys
are never printed or copied into output.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

TARGET = '/switch/pes6-switch/pes6-switch.nro'
TAG = 'pes6-switch-v1'
LABEL = 'Pro Evolution Soccer 6'
NPDM_NAME = 'PES6Sw'
VERSION = '0.1.0'
FORBIDDEN_TIDS = {
    0x052d1913f51f5000,  # PES13-FEXTendo
    0x05b0354496b71000, 0x059a3db219b42000, 0x0548eabb35576000,
    0x05f4548b34236000, 0x056aa1975fd3d000, 0x053d891f6ec02000, 0x05c87a7fe7cff000,
}


def compute_title_id():
    digest = hashlib.sha256((TARGET + '|fxtmem-v1|' + TAG).encode('ascii')).digest()
    tid = 0x0500000000000000 | (int.from_bytes(digest[:8], 'little') & 0x00fffffffffff000)
    if tid in FORBIDDEN_TIDS or (tid & 0xfff) != 0:
        raise ValueError(f'Unexpected Title ID collision: {tid:016x}')
    return tid


def automatic_descriptor():
    # Exact fxtauto-v1 descriptor from pes13_nx/tools/fextendo_low_window.py
    return struct.pack('<8sIIIIQQQQQ', b'FXTAUTO\0', 1, 1, 0, 0,
                       0x0000000800000000, 0x0000007800000000,
                       0x0000000000200000, 0x00000000ffe00000, 0)


def sha256_file(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(*argv, **kwargs):
    return subprocess.run(list(map(str, argv)), check=True, **kwargs)


def make_minimal_icon_jpg(dest, control_icon=None):
    # Use a simple valid 256x256 JPEG if Pillow is absent; fallback to valid minimal JPEG
    # or generate via python if PIL exists. Never copy PES13 game art if we can draw clean art.
    try:
        from PIL import Image, ImageDraw
        img = Image.new('RGB', (256, 256), (12, 26, 46))
        draw = ImageDraw.Draw(img)
        draw.rectangle([14, 14, 241, 241], outline=(56, 189, 248), width=4)
        draw.rectangle([28, 86, 227, 170], fill=(20, 48, 84))
        draw.text((88, 118), 'PES6', fill=(240, 249, 255))
        img.save(dest, format='JPEG', quality=90)
        return
    except Exception:
        pass
    if control_icon and control_icon.is_file():
        shutil.copy2(control_icon, dest)
        return
    raise RuntimeError('Pillow unavailable and no fallback icon provided')


def build_forwarder(control_root, nro_path, keys_path, output_dir, sdk):
    work = Path(tempfile.mkdtemp(prefix='pes6-fwd-'))
    try:
        env = dict(os.environ, DEVKITPRO=str(sdk), DEVKITA64=str(sdk / 'devkitA64'))
        env['PATH'] = f"{sdk / 'devkitA64/bin'}:{sdk / 'tools/bin'}:{env.get('PATH', '')}"

        fwd_src_orig = control_root / 'source/production-v0.4.2/forwarder/source/forwarder'
        hbl_dir = control_root / 'source/forwarder/hbl'
        packer_src_orig = control_root / 'source/production-v0.4.2/forwarder/source/hacbrewpack'

        # 1. Compile forwarder.nso
        fwd_src = work / 'forwarder-source'
        shutil.copytree(fwd_src_orig, fwd_src)
        cc = sdk / 'devkitA64/bin/aarch64-none-elf-gcc'
        flags = ['-O2', '-g', '-march=armv8-a+crc', '-mtune=cortex-a57', '-ffixed-x18', '-fPIE',
                 '-ffunction-sections', '-fdata-sections', '-D__SWITCH__', '-isystem', sdk / 'libnx/include']
        objs = []
        for name in ('main.c', 'trampoline.s'):
            obj = work / (name + '.o')
            run(cc, *flags, '-DVERSION="3.0.0"', '-c', fwd_src / name, '-o', obj, env=env)
            objs.append(obj)
        run(cc, *flags, '-specs=' + str(sdk / 'libnx/switch.specs'), '-Wl,-wrap,exit', *objs,
            '-L' + str(sdk / 'libnx/lib'), '-lnx', '-o', work / 'forwarder.elf', env=env)
        run(sdk / 'tools/bin/elf2nso', work / 'forwarder.elf', work / 'forwarder.nso', env=env)

        # 2. Compile hacbrewpack
        packer_src = work / 'hacbrewpack'
        shutil.copytree(packer_src_orig, packer_src)
        run('make', '-C', packer_src, '-j4', env=env)
        packer_bin = packer_src / 'hacbrewpack'

        # 3. Prepare ExeFS, RomFS, Control
        pack_dir = work / 'pack'
        for sub in ('exefs', 'romfs', 'control'):
            (pack_dir / sub).mkdir(parents=True)

        tid = compute_title_id()
        tid_hex = f'{tid:016x}'
        npdm = json.loads((hbl_dir / 'forwarder.json').read_text(encoding='utf-8'))
        npdm.update(
            name=NPDM_NAME,
            address_space_type=2,
            title_id=hex(tid),
            title_id_range_min=hex(tid),
            title_id_range_max=hex(tid),
            system_resource_size='0',
        )
        (pack_dir / 'forwarder.json').write_text(json.dumps(npdm, indent=2) + '\n', encoding='utf-8')
        run(sdk / 'tools/bin/npdmtool', pack_dir / 'forwarder.json', pack_dir / 'exefs/main.npdm', env=env)
        shutil.copy2(work / 'forwarder.nso', pack_dir / 'exefs/main')
        (pack_dir / 'exefs/fxtauto').write_bytes(automatic_descriptor())

        # Extract NACP from our compiled pes6-fex.nro
        nro_bytes = nro_path.read_bytes()
        exec_size = struct.unpack_from('<I', nro_bytes, 0x18)[0]
        _, _, nacp_off, nacp_len = struct.unpack_from('<4Q', nro_bytes, exec_size + 8)
        nacp = bytearray(nro_bytes[exec_size + nacp_off:exec_size + nacp_off + nacp_len])
        label_bytes = LABEL.encode('ascii')
        for lang in range(16):
            nacp[lang * 0x300:lang * 0x300 + 0x200] = label_bytes.ljust(0x200, b'\0')
        nacp[0x3025:0x3028] = bytes((0, 0, 1))
        nacp[0x30f1:0x30f4] = bytes(3)
        for offset in (0x3080, 0x3088, 0x3090, 0x3098, 0x3148, 0x3150, 0x3158, 0x3160):
            struct.pack_into('<Q', nacp, offset, 0)
        (pack_dir / 'control/control.nacp').write_bytes(nacp)
        pes6_icon = Path(__file__).resolve().parent.parent / 'dist/PES6-Switch-v0.1.0-alpha/pes6-icon.jpg'
        make_minimal_icon_jpg(
            pack_dir / 'control/icon_AmericanEnglish.dat',
            pes6_icon if pes6_icon.is_file() else (control_root / 'source/assets/fextendo-v3/nro-icon.jpg'),
        )

        (pack_dir / 'romfs/nextNroPath').write_text(TARGET, encoding='ascii')
        (pack_dir / 'romfs/nextArgv').write_text(TARGET + ' ' + TAG, encoding='ascii')

        # 4. Read only the two required packing keys securely
        selected = {}
        for line in keys_path.read_text(encoding='utf-8', errors='replace').splitlines():
            name, sep, val = line.partition('=')
            name, val = name.strip(), val.strip()
            if sep and name in ('header_key', 'key_area_key_application_00'):
                expected_len = 64 if name == 'header_key' else 32
                if not re.fullmatch('[0-9a-fA-F]{' + str(expected_len) + '}', val):
                    raise ValueError('Invalid packing key format')
                selected[name] = val
        if len(selected) != 2:
            raise ValueError('Missing header_key or key_area_key_application_00 in keys file')

        with tempfile.TemporaryDirectory(prefix='pes6-keys-') as kdir:
            kfile = Path(kdir) / 'keys.dat'
            kfile.touch(mode=0o600)
            kfile.write_text(''.join(f'{k} = {v}\n' for k, v in selected.items()), encoding='ascii')
            res = subprocess.run(
                [str(packer_bin), '--keyset', str(kfile), '--titleid', tid_hex,
                 '--nologo', '--nopatchnacplogo', '--plaintext', '--keepncadir'],
                cwd=pack_dir, capture_output=True
            )
        if res.returncode != 0:
            raise RuntimeError('hacbrewpack failed (output suppressed to protect key material)')

        nsp_src = pack_dir / 'hacbrewpack_nsp' / f'{tid_hex}.nsp'
        output_dir.mkdir(parents=True, exist_ok=True)
        nsp_dst = output_dir / 'PES6-Switch.nsp'
        shutil.copy2(nsp_src, nsp_dst)

        report = {
            'nsp': nsp_dst.name,
            'sha256': sha256_file(nsp_dst),
            'size': nsp_dst.stat().st_size,
            'title_id': tid_hex,
            'name': LABEL,
            'npdm_name': NPDM_NAME,
            'version': VERSION,
            'target': TARGET,
            'address_space': '32-bit no-alias; optional 39-bit low-window via fxtauto-v1',
            'nro_sha256': sha256_file(nro_path),
            'hardware_tested': False,
        }
        (output_dir / 'forwarder-build.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
        print(json.dumps(report, indent=2))
    finally:
        shutil.rmtree(work, ignore_errors=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--control', type=Path, required=True)
    parser.add_argument('--nro', type=Path, required=True)
    parser.add_argument('--keys', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--sdk', type=Path, default=Path('/opt/devkitpro'))
    args = parser.parse_args()
    build_forwarder(args.control.resolve(), args.nro.resolve(), args.keys.resolve(), args.output.resolve(), args.sdk.resolve())
    return 0


if __name__ == '__main__':
    sys.exit(main())
