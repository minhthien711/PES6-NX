"""Package the verified PES6-FEXTendo v0.1.0-alpha SD ZIP, manifest, and SHA256SUMS.

Excludes commercial game executables/data, private registry exports, logs, and keys.
"""

import argparse
from hashlib import sha256
import json
from pathlib import Path
import shutil
import sys
import zipfile


FORBIDDEN_NAMES = {'pes6.exe', 'settings.exe', 'pes2013.exe', 'pes6-install.reg',
                   'pes13-install.reg', 'prod.keys', 'title.keys', 'pes13-fex.nro'}


def sha256_file(path):
    return sha256(path.read_bytes()).hexdigest()


def package_alpha(stage_dir, nro_build_dir, output_dir):
    stage_dir = stage_dir.resolve()
    nro_build_dir = nro_build_dir.resolve()
    output_dir = output_dir.resolve()

    nro_src = nro_build_dir / 'pes6-switch.nro'
    nsp_src = nro_build_dir / 'PES6-Switch.nsp'
    build_json = json.loads((nro_build_dir / 'build.json').read_text(encoding='utf-8'))
    fwd_json = json.loads((nro_build_dir / 'forwarder-build.json').read_text(encoding='utf-8'))
    stage_json = json.loads((stage_dir / 'stage.json').read_text(encoding='utf-8'))

    if sha256_file(nro_src) != build_json['sha256'] or sha256_file(nro_src) != stage_json['nro_sha256']:
        raise ValueError('Staged NRO does not match build.json')
    if sha256_file(nsp_src) != fwd_json['sha256']:
        raise ValueError('NSP does not match forwarder-build.json')

    if output_dir.exists():
        shutil.rmtree(output_dir)
    output_dir.mkdir(parents=True)

    nro_out = output_dir / 'pes6-switch.nro'
    nsp_out = output_dir / 'PES6-Switch.nsp'
    zip_out = output_dir / 'PES6-Switch-v0.1.0-alpha-sd.zip'
    shutil.copy2(nro_src, nro_out)
    shutil.copy2(nsp_src, nsp_out)

    zip_entries = 0
    with zipfile.ZipFile(zip_out, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for item in sorted(stage_dir.rglob('*')):
            rel = item.relative_to(stage_dir).as_posix()
            if item.name.lower() in FORBIDDEN_NAMES or item.suffix.lower() in ('.afs', '.reg', '.log'):
                raise ValueError(f'Forbidden private/game file in stage directory: {rel}')
            if 'pes13-fex' in rel or 'pes13-nx' in rel:
                raise ValueError(f'Legacy PES13 path in stage directory: {rel}')
            if item.is_dir():
                zf.writestr(rel.rstrip('/') + '/', '')
            else:
                zf.write(item, rel)
                zip_entries += 1
        zf.write(nsp_src, 'PES6-Switch.nsp')
        zip_entries += 1

    # Readback verification
    with zipfile.ZipFile(zip_out, 'r') as zf:
        bad = zf.testzip()
        if bad is not None:
            raise ValueError(f'ZIP integrity check failed on {bad}')
        names = set(zf.namelist())
        for required in ('switch/pes6-switch/pes6-switch.nro', 'switch/pes6-switch/configuration.ini',
                         'switch/pes6-switch/drive_c/PES6/dat/', 'PES6-Switch.nsp'):
            if required not in names:
                raise ValueError(f'Missing required ZIP member: {required}')

    manifest = {
        'name': 'Pro Evolution Soccer 6',
        'version': 'v0.1.0-alpha',
        'hardware_tested': False,
        'eden_tested': True,
        'runtime_catalog_id': stage_json['runtime_catalog_id'],
        'runtime_files_verified': stage_json['files_verified'],
        'title_id': fwd_json['title_id'],
        'forwarder_target': fwd_json['target'],
        'address_space': fwd_json['address_space'],
        'game_data_included': False,
        'private_registry_included': False,
        'artifacts': {
            zip_out.name: {'size': zip_out.stat().st_size, 'sha256': sha256_file(zip_out), 'files': zip_entries},
            nro_out.name: {'size': nro_out.stat().st_size, 'sha256': sha256_file(nro_out)},
            nsp_out.name: {'size': nsp_out.stat().st_size, 'sha256': sha256_file(nsp_out)},
        },
    }
    manifest_out = output_dir / 'manifest.json'
    manifest_out.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')

    sums = [f"{sha256_file(p)}  {p.name}" for p in (zip_out, nro_out, nsp_out, manifest_out)]
    (output_dir / 'SHA256SUMS').write_text('\n'.join(sums) + '\n', encoding='ascii', newline='\n')
    print(json.dumps(manifest, indent=2))
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stage', type=Path, required=True)
    parser.add_argument('--nro-build', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    return package_alpha(args.stage, args.nro_build, args.output)


if __name__ == '__main__':
    sys.exit(main())
