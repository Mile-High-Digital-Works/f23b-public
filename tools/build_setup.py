# SPDX-License-Identifier: MIT
"""Bundle the committed aircraft ZIP and Python/Tk into one Windows setup EXE."""
import argparse
import hashlib
import importlib.metadata
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def checksum_text(paths):
    rows = []
    for path in sorted(paths, key=lambda p: p.name):
        digest = hashlib.sha256()
        with path.open('rb') as stream:
            for chunk in iter(lambda: stream.read(1024 * 1024), b''):
                digest.update(chunk)
        rows.append(f'{digest.hexdigest()}  {path.name}\n')
    return ''.join(rows)


def release_inputs(archive, companion_dir):
    inputs = [archive, archive.with_name(archive.stem + '-source.zip'),
              archive.with_name(archive.stem + '-Pilot-Guide.html')]
    checksums = archive.parent / 'SHA256SUMS.txt'
    if checksums.read_text(encoding='utf-8') != checksum_text(inputs):
        raise SystemExit('Expected the original three package checksums. Preserve existing release files.')
    if companion_dir is not None:
        guide = (ROOT / 'docs/CAMPAIGNS.md').read_text(encoding='utf-8')
        builds = set(re.findall(r'F-23B-Retribution-([0-9a-f]+)-(?:Windows|source)\.zip', guide))
        if len(builds) != 1:
            raise SystemExit('Expected one companion release in the campaign guide')
        prefix = 'F-23B-Retribution-' + builds.pop()
        for suffix in ('-Windows.zip', '-source.zip'):
            path = companion_dir / (prefix + suffix)
            if not path.is_file() or path.name not in guide:
                raise SystemExit(f'Missing companion archive or guide entry: {path}')
            inputs.append(path)
    return inputs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--aircraft-zip', type=Path, required=True)
    parser.add_argument('--companion-dir', type=Path,
                        help='Include both companion archives in the final six release checksums')
    args = parser.parse_args()
    if os.name != 'nt':
        parser.error('Build the Windows installer on Windows')
    if subprocess.check_output(['git', 'status', '--porcelain'], cwd=ROOT).strip():
        parser.error('Commit source changes before building')
    commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    archive = args.aircraft_zip.resolve(strict=True)
    with zipfile.ZipFile(archive) as z:
        release = json.loads(z.read('F-23B-docs/release.json'))
    if release['corresponding_source_commit'] != commit:
        parser.error('Repackage the aircraft from the current source commit first')
    name = archive.stem + '-Setup'
    exe = archive.parent / (name + '.exe')
    if exe.exists():
        parser.error(f'Preserve existing installer: {exe}')
    inputs = release_inputs(archive, args.companion_dir)
    work = ROOT / 'build/setup' / commit[:12]
    work.mkdir(parents=True, exist_ok=True)
    shutil.copy2(archive, work / 'payload.zip')
    notices = work / 'runtime-notices'
    notices.mkdir(exist_ok=True)
    shutil.copy2(Path(sys.base_prefix) / 'LICENSE.txt', notices / 'Python-LICENSE.txt')
    shutil.copy2(Path(sys.base_prefix) / 'tcl/tk8.6/license.terms', notices / 'Tk-LICENSE.txt')
    distribution = importlib.metadata.distribution('PyInstaller')
    license_file = next(p for p in distribution.files if str(p).endswith('COPYING.txt'))
    shutil.copy2(distribution.locate_file(license_file), notices / 'PyInstaller-COPYING.txt')
    subprocess.run([sys.executable, '-m', 'PyInstaller', '--noconfirm', '--clean',
                    '--onefile', '--windowed', '--noupx',
                    '--name', name, '--paths', str(ROOT),
                    '--distpath', str(archive.parent), '--workpath', str(work / 'objects'),
                    '--specpath', str(work), '--add-data', str(work / 'payload.zip') + ':.',
                    '--add-data', str(notices) + ':runtime-notices',
                    str(ROOT / 'setup_f23b.py')], cwd=ROOT, check=True)
    final = checksum_text(inputs + [exe])
    # Recheck the staged inventory after the potentially long build.
    release_inputs(archive, args.companion_dir)
    checksums = archive.parent / 'SHA256SUMS.txt'
    pending = checksums.with_suffix('.pending')
    with pending.open('x', encoding='utf-8') as stream:
        stream.write(final)
    pending.replace(checksums)
    print(exe)
    print(final)


if __name__ == '__main__':
    main()
