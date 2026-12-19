"""Build C49 native NRO (C48 JIT 128 default + embedded locked background, blur, and icon)."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zlib
from zipfile import ZipFile, ZIP_DEFLATED

RELEASE = Path(__file__).resolve().parent
ROOT = RELEASE.parent.parent
CACHE = Path('/root/pes-build')
SDK = Path('/opt/devkitpro')
VERSION = '0.1.0-C49-ART'
SHELL_SHA = 'e5cfb72e388dac69b965a3aed9c415e4e5919830271256596f4a189b60474e98'
CATALOG = '3f140b2337ef60575e8847963d57577a8b333274886f58b991a5a366c4549cc9'
MARKERS = (
    b'0.1.0-C49-ART', b'[PES6-JIT-C48]', b'FEX JIT block size',
    b'128 (Default)', b'500 (Legacy)', b'[PES6-WARMUP-C44]',
    b'Pes 6 PC Port Nintedo', b'by Minh Thien',
    b'C39 ML shell32 compatibility build', CATALOG.encode(), SHELL_SHA.encode(),
)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    shell = ROOT / 'dist/PES6-Switch-v0.1.0-C39-ML/shell32.dll'
    art_dir = RELEASE / 'art'
    if sha(shell) != SHELL_SHA:
        raise ValueError('C39 shell32 SHA mismatch')
    work = Path(tempfile.mkdtemp(prefix='pes6-c49-art-', dir=CACHE)) / 'native'
    jobs = min(os.cpu_count() or 4, 8)
    env = dict(os.environ, DEVKITPRO=str(SDK), DEVKITA64=str(SDK / 'devkitA64'))
    env['PATH'] = os.pathsep.join((str(SDK / 'devkitA64/bin'), str(SDK / 'tools/bin'), env['PATH']))
    command = [
        sys.executable, '-B', str(ROOT / 'tools/build_pes6_nro.py'),
        '--upstream', str(ROOT / 'toolchain/fextendo-v0.4.2-control/source/production-v0.4.2'),
        '--prepared', str(CACHE / 'prepared-v042'), '--cache', str(CACHE), '--sdk', str(SDK),
        '--work', str(work), '--jobs', str(jobs), '--shell32', str(shell),
        '--fps-menu', '--warmup', '--branding', '--stability', '--jit128-default',
        '--embed-art', str(art_dir),
    ]
    print('C49 build:', work, flush=True)
    subprocess.run(command, env=env, check=True)
    nro = work / 'pes6-switch.nro'
    receipt = json.loads((work / 'build.json').read_bytes())
    data = nro.read_bytes()
    if receipt.get('version') != VERSION or receipt.get('sha256') != hashlib.sha256(data).hexdigest():
        raise ValueError('C49 receipt/version mismatch')
    if receipt.get('runtime_catalog_id') != CATALOG or receipt.get('shell32_sha256') != SHELL_SHA:
        raise ValueError('C49 catalog/shell32 mismatch')
    for m in MARKERS:
        if m not in data:
            raise ValueError(f'Missing marker {m!r}')
    # Confirm SD artwork paths are no longer loaded by fx_art_load
    for removed in (b'/launcher/background.rgba', b'/launcher/blur.rgba', b'/launcher/icon.rgba'):
        if removed in data:
            raise ValueError(f'SD artwork path still present in NRO: {removed!r}')
    # Confirm compressed blobs are embedded intact
    for name in ('background.rgba', 'blur.rgba', 'icon.rgba'):
        zblob = zlib.compress((art_dir / name).read_bytes(), 9)
        if zblob not in data:
            raise ValueError(f'Embedded compressed blob missing from NRO: {name}')

    shutil.copy2(nro, RELEASE / 'pes6-switch.nro')
    shutil.copy2(shell, RELEASE / 'shell32.dll')
    (RELEASE / 'build.json').write_text(json.dumps(receipt, indent=2) + '\n', encoding='utf-8')
    if (work / 'build.log').is_file():
        shutil.copy2(work / 'build.log', RELEASE / 'nro-build.log')

    dxvk_conf = ROOT / 'dist/PES6-Switch-v0.1.0-C48-JIT128/dxvk.conf'
    shutil.copy2(dxvk_conf, RELEASE / 'dxvk.conf')
    files = [
        (nro, 'switch/pes6-switch/pes6-switch.nro'),
        (shell, 'switch/pes6-switch/drive_c/windows/syswow64/shell32.dll'),
        (RELEASE / 'dxvk.conf', 'switch/pes6-switch/drive_c/PES6/dxvk.conf'),
    ]
    package = RELEASE / 'PES6-Switch-v0.1.0-C49-LockedArt-SD.zip'
    with ZipFile(package, 'w', ZIP_DEFLATED) as z:
        for path, member in files:
            z.write(path, member)
    print('C49 NRO SHA256:', sha(RELEASE / 'pes6-switch.nro'), 'bytes:', (RELEASE / 'pes6-switch.nro').stat().st_size, flush=True)
    print('C49 ZIP SHA256:', sha(package), 'bytes:', package.stat().st_size, flush=True)
    print('C49_BUILD_OK', flush=True)


if __name__ == '__main__':
    main()
