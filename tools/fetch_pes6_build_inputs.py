"""Cache the pinned production r6 archive and stage its verified base NRO."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sys
from tempfile import NamedTemporaryFile
from urllib.request import urlopen
from zipfile import ZipFile


ROOT = Path(__file__).resolve().parents[1]
ARCHIVE_SHA = '4e065e65f1d6699b0233a558b0730ddc77f55f7a0f96405ce57c665f8402a88e'
MEMBER = 'switch/pes13-fex/pes13-fex.nro'


def save_verified(destination, expected, open_source):
    if destination.exists():
        with destination.open('rb') as current:
            if hashlib.file_digest(current, 'sha256').hexdigest() != expected:
                raise ValueError(f'Existing file has unexpected contents: {destination}')
        return
    destination.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile(dir=destination.parent, delete=False) as output:
        temporary = Path(output.name)
    try:
        with open_source() as source, temporary.open('wb') as output:
            shutil.copyfileobj(source, output)
        with temporary.open('rb') as data:
            if hashlib.file_digest(data, 'sha256').hexdigest() != expected:
                raise ValueError(f'SHA-256 mismatch for {destination.name}')
        temporary.replace(destination)
    finally:
        temporary.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive', type=Path, help='use a previously downloaded official ZIP')
    args = parser.parse_args()
    lock = json.loads((ROOT / 'pes13_nx/release/runtime-lock.json').read_bytes())
    if lock['sha256'] != ARCHIVE_SHA or lock['tag'] != 'runtime-production-r6':
        raise ValueError('Expected the production r6 release lock')
    name = 'fextendo-runtime-production-r6.zip'
    archive = ROOT / 'toolchain' / name
    url = f'https://github.com/Ibnuard/pes13_nx/releases/download/runtime-production-r6/{name}'
    save_verified(archive, ARCHIVE_SHA,
                  lambda: args.archive.open('rb') if args.archive else urlopen(url, timeout=45))
    destination = ROOT / 'toolchain/r6-recovered/pes13-fex.nro'
    with ZipFile(archive) as package:
        save_verified(destination, lock['binaries'][MEMBER], lambda: package.open(MEMBER))
    print(f'Verified r6 baseline: {destination}')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError) as exc:
        sys.exit(str(exc))
