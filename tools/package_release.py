# SPDX-License-Identifier: MIT
"""Package the pinned aircraft files with the committed source."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import zipfile

from verify_source import verify
from release_assets import branding, fix_mission
from quickstart_fuel import validate_quickstarts

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from setup_f23b import KNEEBOARD_PAGE, PRACTICE_PAGES
from practice_flights import LESSONS
PIN = 'config/releases/release-v1.6.2.json'
DOCS = 'F-23B-docs/'
TEXT = ('.lua', '.lods', '.txt')
NOTICES = ['LICENCE.md', 'CREDITS.md', 'INSTALL.md', 'KNOWN_ISSUES.md',
           'docs/CAMPAIGNS.md', 'docs/PVE_SERVER.md',
           'docs/PILOT_GUIDE.md', 'docs/RELEASE_NOTES.md', 'docs/images/f23b-cockpit.jpg',
           'docs/PILOT_GUIDE.html']


def sha(data):
    return hashlib.sha256(data).hexdigest()


def livery_inventory(pin, source_files):
    record = pin.get('livery_inventory')
    if not record:
        if pin['name'] == 'F-23B-v1.6.2':
            raise ValueError('Missing current livery inventory')
        return 'config/licensing/liveries-v1.4.json'
    if record != f"config/licensing/liveries-{pin['name'].removeprefix('F-23B-')}.json":
        raise ValueError('Livery inventory version mismatch')
    review = json.loads(source_files[record])
    if (review['inventory_version'] != pin['name'] or
            review['model_sha256'] != pin['runtime_files']['F-23B/Shapes/F-23B-visual.edm']):
        raise ValueError('Livery model or release mismatch')
    for kind in ('distant', 'contact'):
        model = f'F-23B/Shapes/F-23B-{kind}.edm'
        if model in pin['runtime_files'] and review.get(kind + '_model_sha256') != pin['runtime_files'][model]:
            raise ValueError(f'Livery {kind} model mismatch')
    items = [pair for scheme in review['schemes'] for pair in scheme['files'].items()]
    if len(items) != len(dict(items)) or dict(items) != pin['livery_files']:
        raise ValueError('Livery inventory is incomplete, duplicated or stale')
    shared = review.get('shared_texture')
    if shared:
        key = shared['runtime_path']
        if pin['runtime_files'].get(key) != shared['sha256']:
            raise ValueError('Shared material does not match its source')
        origins = shared['original_maps']
        used = set()
        for scheme in review['schemes']:
            if 'shared_roughmet' not in scheme:
                continue
            script = next(n for n in scheme['files'] if n.endswith('/description.lua'))
            text = source_files['Liveries/F-23B/' + script]
            token = f'ROUGHNESS_METALLIC, "{Path(key).stem}", true'.encode()
            if scheme['shared_roughmet'] != key or text.count(token) != 1:
                raise ValueError('Shared material binding mismatch')
            used.add(script.split('/')[0])
        if (len(used) != len(origins) or used != {n.split('/')[0] for n in origins}
                or set(origins.values()) != {shared['sha256']}):
            raise ValueError('Shared material provenance mismatch')
    return record


def zip_bytes(files):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in sorted(files.items()):
            info = zipfile.ZipInfo(name, (2026, 10, 6, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            z.writestr(info, data)
    return buffer.getvalue()


def validate_edition(pin, runtime, sources):
    """Reject mismatched source, flight library or mission sets before packaging."""
    edition = pin.get('edition')
    if edition not in ('production', 'engineering'):
        raise ValueError('Unknown build edition')
    internal = edition == 'engineering'
    markers = ('native/force-bridge/flight_test_recorder.hpp',
               'native/force-bridge/flight_test_recorder_tests.cpp',
               'tools/flight_tests.py', 'tests/tools/test_flight_tests.py')
    if any((path in sources) != internal for path in markers):
        raise ValueError('Source edition mismatch')
    dll = runtime['F-23B-Player/bin/F23B_ForceBridge.dll']
    if any((marker in dll) != internal for marker in
           (b'yaw_corrected_rad', 'F23B-flight-'.encode('utf-16le'))):
        raise ValueError('Bridge edition mismatch')
    helper = runtime['F-23B-Player/bin/F23B_Radar.dll']
    if (b'luaopen_f23b_energy_diag' in helper) != internal:
        raise ValueError('Helper edition mismatch')
    prefix = 'F-23B/Missions/QuickStart/F-23B - Caucasus - '
    normal = {prefix + title + '.miz' for title in
              ('Cold Start', 'Hot Start', 'Free Flight', *LESSONS)}
    missions = {n for n in runtime if n.lower().endswith('.miz')}
    if not normal <= missions or len(missions) != len(normal) + (5 if internal else 0):
        raise ValueError('Mission edition mismatch')
    if not internal and any(b'private_trace' in b.lower() for n,b in runtime.items() if n.endswith('.lua')):
        raise ValueError('Verbose logging in production')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runtime-dir', type=Path, required=True,
                        help='Folder that contains the staged F-23B and F-23B-Player module folders')
    parser.add_argument('--liveries-dir', type=Path, required=True,
                        help='Folder containing the ten pinned F23B livery folders')
    parser.add_argument('--pin', default=PIN,
                        help='Committed config/releases/release-*.json for the accepted runtime')
    args = parser.parse_args()
    if subprocess.check_output(['git', 'status', '--porcelain'], cwd=ROOT).strip():
        raise SystemExit('Commit the source changes before packaging')
    verify()
    commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    source = subprocess.check_output(['git', 'archive', '--format=zip', 'HEAD'], cwd=ROOT)
    with zipfile.ZipFile(io.BytesIO(source)) as z:
        source_files = {n: z.read(n) for n in z.namelist() if not n.endswith('/')}
    pin_path = Path(args.pin)
    if (pin_path.is_absolute() or '..' in pin_path.parts
            or pin_path.parent.as_posix() != 'config/releases'
            or not pin_path.name.startswith('release-') or pin_path.suffix != '.json'):
        raise SystemExit('The release pin must be a committed config/releases/release-*.json')
    pin = json.loads(source_files[pin_path.as_posix()])
    name = pin['name']

    runtime = {p.relative_to(args.runtime_dir).as_posix(): p.read_bytes()
               for p in args.runtime_dir.rglob('*') if p.is_file()}
    if set(runtime) != set(pin['runtime_files']):
        raise SystemExit('Runtime inventory differs from the pinned flown build')
    for n, expected in pin['runtime_files'].items():
        if sha(runtime[n]) != expected:
            raise SystemExit(f'Runtime hash mismatch: {n}')

    validate_edition(pin, runtime, source_files)
    files = {n: b for n, b in runtime.items() if n not in pin['removed']}
    # Every shipped script and configuration file is the committed source file.
    committed = {n[len('Mods/aircraft/'):] for n in source_files if n.startswith('Mods/aircraft/')}
    if committed != {n for n in files if n.endswith(TEXT)}:
        raise SystemExit('Committed module source and shipped text files differ')
    for n in pin['from_source']:
        files[n] = source_files['Mods/aircraft/' + n]
    for n in committed - set(pin['from_source']):
        if files[n] != source_files['Mods/aircraft/' + n]:
            raise SystemExit(f'Shipped file differs from committed source: {n}')
    graphics = branding(args.runtime_dir)
    if not graphics.keys() <= files.keys():
        raise SystemExit('Unexpected menu graphics inventory')
    files.update(graphics)
    missions = [n for n in files if n.endswith('.miz')]
    if not pin.get('runtime_is_final', False):
        for n in missions:
            files[n] = fix_mission(files[n])
    if pin.get('runtime_is_final', False):
        validate_quickstarts(files)
        for n, data in files.items():
            if data != runtime[n]:
                raise SystemExit('Final runtime differs from the installed aircraft: ' + n)

    # Both installation methods use this exact profile-relative inventory.
    files = {'Mods/aircraft/' + n: data for n, data in files.items()}
    liveries = {p.relative_to(args.liveries_dir).as_posix(): p.read_bytes()
                for p in args.liveries_dir.rglob('*') if p.is_file()}
    if {n: sha(b) for n, b in liveries.items()} != pin['livery_files']:
        raise SystemExit('Livery inventory or hashes differ from the cleared build')
    for n, data in liveries.items():
        target = 'Liveries/F-23B/' + n
        if n.endswith('.lua') and data != source_files[target]:
            raise SystemExit('Livery script differs from committed source: ' + n)
        files[target] = data

    files[KNEEBOARD_PAGE] = source_files['docs/images/f23b-kneeboard.jpg']

    for page in PRACTICE_PAGES:
        files[page] = source_files['docs/images/' + Path(page).name]
    livery_inventory(pin, source_files)  # Checked here. The record stays in the source archive.
    for n in NOTICES:
        files[DOCS + n] = source_files[n]
    files[DOCS + 'known-installations.json'] = source_files['config/releases/known-installations.json']
    files[DOCS + 'dcs-requirements.json'] = source_files['config/releases/dcs-requirements.json']
    files[DOCS + 'NOTICES.md'] = (
        f'# {name}\n\n'
        'THIS MATERIAL IS NOT MADE OR SUPPORTED BY EAGLE DYNAMICS SA.\n\n'
        'Requires an installed, activated DCS: F/A-18C Hornet. Read INSTALL.md.\n'
        'Software: GPL-3.0-or-later with retained file-level MIT grants.\n'
        'Visual derivatives: SytaPastel YF-23, CGTrader product 2046482.\n'
        'See LICENCE.md and CREDITS.md for full terms and component notices.\n'
    ).encode()
    files[DOCS + 'SOURCE.md'] = (
        '# Corresponding software source\n\n'
        f'Companion archive: `{name}-source.zip`.\n\n'
        f'Repository: https://github.com/Mile-High-Digital-Works/f23b-public/tree/{commit}\n\n'
        'The companion contains source, build scripts, tests, license notices, and\n'
        'BUILDING.md. SDK headers and licensed visual sources are external inputs.\n'
        f'Source archive SHA-256: `{sha(source)}`.\n'
    ).encode()
    manifest = dict(name=name, edition=pin['edition'], kind=pin.get('kind', 'RELEASE'), dcs_version=pin['dcs_version'],
                    description=pin['description'],
                    source_repository='https://github.com/Mile-High-Digital-Works/f23b-public',
                    corresponding_source_commit=commit, release_tooling_source=commit,
                    corresponding_source_archive=name + '-source.zip',
                    corresponding_source_sha256=sha(source),
                    files={n: sha(b) for n, b in sorted(files.items())})
    files[DOCS + 'release.json'] = (json.dumps(manifest, indent=2) + '\n').encode()

    changed = set(pin['from_source']) | graphics.keys() | set(missions)
    assert all(files['Mods/aircraft/' + n] == runtime[n]
               for n in runtime if n not in pin['removed'] and n not in changed)
    output = ROOT / 'dist' / name / commit[:12]
    try:
        output.mkdir(parents=True)
    except FileExistsError:
        raise SystemExit(f'Preserve existing release output and checksums: {output}')
    assets = {name + '.zip': zip_bytes(files), name + '-source.zip': source,
              name + '-Pilot-Guide.html': source_files['docs/PILOT_GUIDE.html']}
    for asset, data in assets.items():
        (output / asset).write_bytes(data)
    checksums = ''.join(f'{sha(data)}  {asset}\n' for asset, data in sorted(assets.items()))
    (output / 'SHA256SUMS.txt').write_text(checksums, encoding='utf-8')
    (output / 'RELEASE_NOTES.md').write_bytes(source_files['docs/RELEASE_NOTES.md'])
    kept = sum(1 for n in files if n.startswith('Mods/aircraft/'))
    print(f'PASS: {kept} staged module files; {len(pin["removed"])} unused files removed; source commit {commit}')
    print(output)
    print(checksums)


if __name__ == '__main__':
    main()
