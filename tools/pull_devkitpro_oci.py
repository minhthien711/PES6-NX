"""Extract /opt/devkitpro from the official devkitpro/devkita64 OCI image on Docker Hub."""

import io
import json
from pathlib import Path
import sys
import tarfile
import urllib.request


REPO = 'devkitpro/devkita64'
TAG = 'latest'


def get_token():
    url = f'https://auth.docker.io/token?service=registry.docker.io&scope=repository:{REPO}:pull'
    data = json.loads(urllib.request.urlopen(url, timeout=30).read())
    return data['token']


def api_get(url, token, accept=None):
    headers = {'Authorization': f'Bearer {token}'}
    if accept:
        headers['Accept'] = accept
    req = urllib.request.Request(url, headers=headers)
    return urllib.request.urlopen(req, timeout=120)


def main():
    dest = Path(sys.argv[1]) if len(sys.argv) > 1 else Path('/')
    token = get_token()
    manifest_url = f'https://registry-1.docker.io/v2/{REPO}/manifests/{TAG}'
    accept = (
        'application/vnd.oci.image.index.v1+json, '
        'application/vnd.docker.distribution.manifest.list.v2+json, '
        'application/vnd.docker.distribution.manifest.v2+json, '
        'application/vnd.oci.image.manifest.v1+json'
    )
    manifest = json.loads(api_get(manifest_url, token, accept).read())
    if 'manifests' in manifest:
        chosen = None
        for entry in manifest['manifests']:
            plat = entry.get('platform', {})
            if plat.get('os') == 'linux' and plat.get('architecture') == 'amd64':
                chosen = entry['digest']
                break
        if not chosen:
            raise RuntimeError('No linux/amd64 manifest found')
        manifest = json.loads(api_get(
            f'https://registry-1.docker.io/v2/{REPO}/manifests/{chosen}',
            token,
            'application/vnd.docker.distribution.manifest.v2+json, application/vnd.oci.image.manifest.v1+json'
        ).read())

    layers = manifest['layers']
    print(f'Image has {len(layers)} layers; extracting opt/devkitpro into {dest}', flush=True)
    extracted = 0
    for idx, layer in enumerate(layers, 1):
        digest = layer['digest']
        size_mb = layer.get('size', 0) / (1024 * 1024)
        print(f'[{idx}/{len(layers)}] {digest[:19]} ({size_mb:.1f} MB)...', flush=True)
        blob_url = f'https://registry-1.docker.io/v2/{REPO}/blobs/{digest}'
        with api_get(blob_url, token) as resp:
            with tarfile.open(fileobj=resp, mode='r|*') as tar:
                for member in tar:
                    norm = member.name.lstrip('./')
                    if not (norm == 'opt/devkitpro' or norm.startswith('opt/devkitpro/')):
                        continue
                    member.name = norm
                    # Handle OCI whiteouts if any
                    base = Path(norm).name
                    if base.startswith('.wh.'):
                        target = dest / Path(norm).parent / base[4:]
                        if target.exists():
                            import shutil
                            if target.is_dir() and not target.is_symlink():
                                shutil.rmtree(target)
                            else:
                                target.unlink()
                        continue
                    tar.extract(member, path=dest)
                    extracted += 1
    print(f'Done! Extracted {extracted} entries under {dest / "opt/devkitpro"}', flush=True)


if __name__ == '__main__':
    main()
