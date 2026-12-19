"""Assemble the verified PES6 SD layout, with an optional locally built NRO."""

import argparse
from hashlib import file_digest, sha256
import json
from pathlib import Path
import shutil
import sys
from tempfile import TemporaryDirectory

if __package__:
    from .pes6_nro import inspect_nro
    from .pes6_preflight import GAME_EXE, GUEST_CWD, NRO_NAME, SD_ROOT
    from .pes6_runtime import UPSTREAM_PREFIX, catalog_identity, checked_file, runtime_inventory
else:
    from pes6_nro import inspect_nro
    from pes6_preflight import GAME_EXE, GUEST_CWD, NRO_NAME, SD_ROOT
    from pes6_runtime import UPSTREAM_PREFIX, catalog_identity, checked_file, runtime_inventory


CONFIGURATION = '''# Pro Evolution Soccer 6 (PES6-Switch) Wine D3D8 control.
run_guest_tests=0
production=1
profile=0
no_balance=0
controller_keyboard=0
controller_gamepad=0
controller_trace=0
controller_test=0
no_display_devices=0
vulkan_probe=0
fex_fast=1
fex_fastest=0
'''


def load_local_build(build, catalog_id):
    receipt = json.loads((build / 'build.json').read_bytes())
    if receipt.get('nro') != NRO_NAME or receipt.get('runtime_catalog_id') != catalog_id:
        raise ValueError('Build receipt is for another NRO or runtime catalog.')
    payload = (build / NRO_NAME).read_bytes()
    if sha256(payload).hexdigest() != receipt.get('sha256'):
        raise ValueError('PES6 NRO SHA-256 does not match its build receipt.')
    return payload, inspect_nro(payload)


def stage_sd(control, output, build=None):
    control, output = control.resolve(), output.resolve()
    if output.exists() or output.is_relative_to(control):
        raise ValueError('Use a new SD output directory outside the original control package.')
    files, manifest = runtime_inventory(control)
    catalog_id = catalog_identity(files)
    payload, nro_metadata = load_local_build(build, catalog_id) if build else (None, None)
    prefix = output / SD_ROOT.relative_to('/')
    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output.parent, prefix='pes6-sd-') as scratch:
        candidate = Path(scratch) / 'stage'
        runtime = candidate / prefix.relative_to(output)
        for name, size, digest in files:
            source = checked_file(control, UPSTREAM_PREFIX + name, digest, size)
            target = runtime / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, target)
            with target.open('rb') as handle:
                if file_digest(handle, 'sha256').hexdigest() != digest:
                    raise ValueError(f'Staged runtime member changed during copy: {name}')

        for name, digest in manifest.items():
            if name.startswith('licenses/') or name == 'THIRD_PARTY.md':
                source = checked_file(control, name, digest)
                target = candidate / name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source, target)
        (runtime / 'drive_c' / GUEST_CWD.name / 'dat').mkdir(parents=True)
        (runtime / 'drive_c/users/steamuser/Documents').mkdir(parents=True)
        (runtime / 'configuration.ini').write_text(CONFIGURATION, encoding='ascii', newline='\n')
        if payload is not None:
            (runtime / NRO_NAME).write_bytes(payload)
        game = SD_ROOT / 'drive_c' / GUEST_CWD.name / GAME_EXE
        (candidate / 'PES6_STAGE.md').write_text(
            '# Pro Evolution Soccer 6 (PES6-Switch) SD staging\n\n'
            + ('Includes the validated local PES6 NRO.\n\n' if payload is not None else
               'Runtime staging only. No PES6 NRO is present.\n\n')
            + f'The owner supplies the installed Windows PES6 files under `{game.parent}`. '
            f'The launcher expects `{game.name}` and a `dat` directory there.\n', encoding='utf-8')
        information = {
            'runtime_catalog_id': catalog_id, 'files_verified': len(files),
            'nro': nro_metadata, 'nro_sha256': sha256(payload).hexdigest() if payload else None,
            'game_included': False, 'hardware_tested': False,
        }
        (candidate / 'stage.json').write_text(json.dumps(information, indent=2) + '\n', encoding='utf-8')
        candidate.rename(output)
    return information


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--control', type=Path, required=True, help='extracted official FEXTendo v0.4.2 SD package')
    parser.add_argument('--output', type=Path, required=True, help='new directory for the independent SD layout')
    parser.add_argument('--nro-build', type=Path, help='output directory from build_pes6_nro.py containing build.json')
    args = parser.parse_args()
    try:
        result = stage_sd(args.control, args.output, args.nro_build)
    except (KeyError, OSError, ValueError) as error:
        print(f'Could not stage PES6 SD layout: {error}', file=sys.stderr)
        return 1
    print(f'Staged {result["files_verified"]} verified runtime files in {args.output.resolve()}')
    print('PES6 NRO staged.' if result['nro'] else 'Runtime only. PES6 NRO is pending.')
    return 0


if __name__ == '__main__':
    sys.exit(main())
