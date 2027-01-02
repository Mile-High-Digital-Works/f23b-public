# SPDX-License-Identifier: MIT
"""Self-contained F-23B setup.

Installs both aircraft folders into a Saved Games DCS profile. It adds nothing
to the DCS game folder. It restores game files that earlier F-23B releases changed.
"""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import sys
import tempfile
import zipfile

import native_patch

MODULES = ('F-23B', 'F-23B-Player')
RELEASE_VERSION = 'v1.6.2'
STATE = '.f23b-install'  # Earlier releases kept their receipt in the DCS profile.
DOCS = 'F-23B-docs'
MANIFEST = DOCS + '/release.json'
KNEEBOARD_PAGE = 'Kneeboard/F-23B/F-23B-Quick-Reference.jpg'
PRACTICE_PAGES = tuple(f'Kneeboard/F-23B/F-23B-{title}.jpg' for title in (
    '02-Startup', '03-Departure', '04-Approach', '05-Recovery', '06-Navigation'))
MANAGED_PAGES = frozenset((KNEEBOARD_PAGE, *PRACTICE_PAGES))
OCTOBER_3_RELEASE = '40c67d86716bb002726db2da89c9ddfbffc26358'
V14_RELEASE = 'f2cd004b6ec587cca88dda921eb3e23641232246'
UNMANAGED = 'Move the existing F-23B aircraft, supplied liveries, docs and supplied kneeboard cards to a backup location, then run setup again.'
CONNECTION_OFF = ('The F-23B weapon and radar connection is OFF for this DCS build. '
                  'Stock radar missiles such as AIM-120C follow native Hornet launch rules. '
                  'The F-23B friendly-target check is off. '
                  'MALICE, Block II, project HARM operation, radar upgrades and the 640 NM SA scale are unavailable. '
                  'Flight, the native Hornet cockpit and radar, bays, lights and liveries remain available. '
                  'Check the supported DCS version at https://github.com/Mile-High-Digital-Works/f23b-public/releases/latest.')
LEGACY_RELEASE = '35a471ede1df312a8af8ca10283a7cd7cf7ba95f'
# The September 18 release added HOOK to the Hornet cockpit script. Setup removes it.
HOOK_RELEASE = '804920ad2fc51de498fed81daab072c1351aa6a7'
# The September 29 release changed no DCS game files. Setup replaces its modules.
SEPTEMBER_29_RELEASE = '6f9f317c2752a1973ffa33491b1358ffdbd95ab5'
# The October 1 release used the same installation layout on DCS 2.9.30.
OCTOBER_1_RELEASE = '570e13658115bd2baab097cd8161c4672efc958e'
COCKPIT_SCRIPT = 'Mods/aircraft/FA-18C/Cockpit/Scripts/device_init.lua'
HOOK = b'''
-- BEGIN F23B INDEPENDENT WEAPONS
if get_aircraft_type() == 'F-23B' then
    local path = require('lfs').writedir() .. 'Mods/aircraft/F-23B-Player/Cockpit/Weapons/device_setup.lua'
    local script = loadfile(path)
    if script then script() end
end
-- END F23B INDEPENDENT WEAPONS
'''


def cockpit_changes(dcs):
    """Remove the September 18 cockpit connection. This release adds no connection."""
    target = dcs / COCKPIT_SCRIPT
    if not target.exists():
        return []
    regular_tree(target)
    current = target.read_bytes()
    marker = b'-- BEGIN F23B INDEPENDENT WEAPONS'
    if marker not in current:
        return []
    if current.count(marker) != 1 or not current.endswith(HOOK):
        raise ValueError('The F-23B cockpit connection was modified; preserve it before continuing')
    return [(target, current, current[:-len(HOOK)])]


def check_dcs(dcs, config):
    """A new DCS build disables the connection; it does not prevent installation."""
    hornet = dcs / 'Mods/aircraft/FA-18C/bin/FA18C.dll'
    if not hornet.is_file():
        raise ValueError('Install and activate the DCS F/A-18C Hornet first.')
    mismatches = []
    for name, expected in config['binaries'].items():
        path = dcs / name
        regular_tree(path)
        if not path.is_file() or native_patch.sha(path.read_bytes()) != expected:
            mismatches.append(name)
    return mismatches


def regular_tree(path, recursive=True):
    if path.is_symlink() or path.resolve() != path.absolute():
        raise ValueError('Setup will not replace linked folders: ' + str(path))
    if path.exists() and recursive:
        for child in path.rglob('*'):
            if child.is_symlink() or child.resolve() != child.absolute():
                raise ValueError('Setup will not replace linked files: ' + str(child))


def payload_roots(files):
    """Manage individual livery folders and individual supplied kneeboard cards."""
    roots = set()
    for name in files:
        parts = PurePosixPath(name).parts
        if not parts or name.startswith('/') or '\\' in name or ':' in name or '..' in parts:
            raise ValueError('Invalid installation path')
        if len(parts) > 3 and parts[:2] == ('Mods', 'aircraft') and parts[2] in MODULES:
            roots.add('/'.join(parts[:3]))
        elif len(parts) > 3 and parts[:2] == ('Liveries', 'F-23B'):
            roots.add('/'.join(parts[:3]))
        elif len(parts) > 1 and parts[0] == DOCS:
            roots.add(DOCS)
        elif name in MANAGED_PAGES:
            roots.add(name)
        else:
            raise ValueError('Unexpected installation path: ' + name)
    return roots


def unpack(archive, destination):
    with zipfile.ZipFile(archive) as source:
        names = source.namelist()
        if len(names) != len(set(n.lower() for n in names)):
            raise ValueError('Duplicate package entries')
        payload_roots(names)
        source.extractall(destination)
    release = json.loads((destination / MANIFEST).read_text(encoding='utf-8'))
    for name, expected in release['files'].items():
        path = destination / name
        if not path.resolve().is_relative_to(destination.resolve()):
            raise ValueError('Invalid manifest path')
        if not path.is_file() or native_patch.sha(path.read_bytes()) != expected:
            raise ValueError('Damaged download: ' + name)
    actual = {p.relative_to(destination).as_posix() for p in destination.rglob('*') if p.is_file()}
    if actual != set(release['files']) | {MANIFEST}:
        raise ValueError('Package inventory mismatch')
    payload_roots(actual)
    for module in MODULES:
        if not (destination / 'Mods/aircraft' / module / 'entry.lua').is_file():
            raise ValueError('Incomplete aircraft download')
    return release


def receipt_directory(profile):
    """Keep setup bookkeeping outside the profile so ZIP and setup payloads are identical."""
    base = Path(os.environ.get('LOCALAPPDATA', tempfile.gettempdir()))
    key = hashlib.sha256(str(profile.resolve()).casefold().encode()).hexdigest()[:24]
    return base / 'F-23B' / 'installs' / key


def managed_paths(profile, roots):
    """Visit exactly the roots Setup replaces. Abort on inaccessible directories."""
    def fail(error):
        raise error

    for root in sorted(roots):
        folder = profile / root
        regular_tree(folder, recursive=False)
        try:
            folder.stat()
        except FileNotFoundError:
            continue
        if root in MANAGED_PAGES:
            if not folder.is_file():
                raise ValueError(UNMANAGED)
            yield root
            continue
        if not folder.is_dir():
            raise ValueError(UNMANAGED)
        for directory, folders, files in os.walk(folder, onerror=fail):
            for child in folders + files:
                regular_tree(Path(directory) / child, recursive=False)
            for name in files:
                yield (Path(directory) / name).relative_to(profile).as_posix()


def installed_files(profile, roots):
    return {name: native_patch.sha((profile / name).read_bytes())
            for name in managed_paths(profile, roots)}


LISTED_FILES = 20  # Keeps the message inside one dialog. The rest are counted.


def listed(names):
    names = sorted(names)
    more = len(names) - LISTED_FILES
    return '\n'.join(names[:LISTED_FILES]) + (f'\n... and {more} more' if more > 0 else '')


def added_file_notice(names, catalog):
    """Name every added file at once, so one pass is enough to move them all."""
    names = sorted(names)
    previous = any(name in item['files'] for name in names for item in catalog)
    if len(names) == 1:
        hint = ' An older release included this path. Check for a ZIP overlay.' if previous else ''
        return f'Preserve this added file outside the installation before continuing: {names[0]}.{hint}'
    hint = '\nAn older release included some of these paths. Check for a ZIP overlay.' if previous else ''
    return ('Preserve these added files outside the installation before continuing:\n'
            + listed(names) + hint)


def changed_file_notice(profile, names):
    names = sorted(names)
    if len(names) == 1:
        return 'Move this changed file to a backup location before continuing: ' + str(profile / names[0])
    return ('Move these changed files to a backup location before continuing:\n'
            + listed(str(profile / name) for name in names))


def manual_install(profile, candidates):
    for candidate in candidates:
        expected = candidate['files']
        actual = installed_files(profile, payload_roots(expected))
        if actual.keys() > expected.keys() and all(actual[n] == h for n, h in expected.items()):
            raise ValueError(added_file_notice(actual.keys() - expected.keys(), candidates))
        if expected and actual == expected:
            return dict(source_commit=candidate['source_commit'], files=expected,
                        profile=str(profile))
    raise ValueError(UNMANAGED)


class ElevationRequired(Exception):
    pass


def is_admin():
    if os.name != 'nt':
        return False
    import ctypes
    return bool(ctypes.windll.shell32.IsUserAnAdmin())


def selected_folders(dcs, profile):
    dcs, profile = dcs.resolve(strict=True), profile.resolve(strict=True)
    if dcs == profile or profile.is_relative_to(dcs) or dcs.is_relative_to(profile):
        raise ValueError('Choose the DCS game folder and a separate Saved Games DCS profile')
    if not (profile / 'Config').is_dir() and not (profile / 'Logs').is_dir():
        raise ValueError('Choose your Saved Games DCS profile (the folder containing Config or Logs)')
    return dcs, profile


def verification_result(dcs, profile, archive):
    dcs, profile = selected_folders(dcs, profile)
    requirements = DOCS + '/dcs-requirements.json'
    catalog_path = DOCS + '/known-installations.json'
    with zipfile.ZipFile(archive) as package:
        manifest = package.read(MANIFEST)
        release = json.loads(manifest)
        bundled_requirements = package.read(requirements)
        catalog = json.loads(package.read(catalog_path))['releases']
    bundled = dict(name=release['name'], source_commit=release['corresponding_source_commit'],
                   files={**release['files'], MANIFEST: native_patch.sha(manifest)})

    try:
        regular_tree(profile / MANIFEST, recursive=False)
        installed_manifest = native_patch.sha((profile / MANIFEST).read_bytes())
    except (OSError, ValueError):
        installed_manifest = None
    installed = next((item for item in [bundled, *catalog]
                      if installed_manifest and item['files'].get(MANIFEST) == installed_manifest), None)
    reference = installed or bundled
    expected = reference['files']
    roots = payload_roots(expected)
    extras = []
    incomplete = []
    for root in sorted(roots):
        try:
            extras.extend(n for n in managed_paths(profile, [root]) if n not in expected)
        except (ValueError, OSError):
            incomplete.append(root)

    def identity(item):
        return f'{item["name"]} ({item["source_commit"][:12]})'

    report = ['F-23B installation check',
              'Installed release: ' + (identity(installed) if installed else
                                       'unknown (missing or unrecognized release manifest)'),
              'Bundled release: ' + identity(bundled),
              'Compared with: ' + identity(reference)]
    if installed and installed is not bundled:
        report.append('The installed build differs from Setup. File counts refer to the installed build.')
    differences = {'Missing': [], 'Modified': [], 'Unreadable or linked': []}
    for name, checksum in sorted(expected.items()):
        path = profile / name
        try:
            regular_tree(path, recursive=False)
            digest = native_patch.sha(path.read_bytes())
        except FileNotFoundError:
            differences['Missing'].append(name)
        except (OSError, ValueError):
            differences['Unreadable or linked'].append(name)
        else:
            if digest != checksum:
                differences['Modified'].append(name)

    matched = len(expected) - sum(len(files) for files in differences.values())
    report.append(f'Files match: {matched}/{len(expected)}')
    for heading, files in differences.items():
        report.append(f'{heading}: {len(files)}')
        if len(files) < len(expected):
            report.extend('  ' + name for name in files)

    report.append(f'Added files in managed locations: {len(extras)}')
    if extras:
        report.append('Back up added files outside the installation before repair or removal.')
    if any(n in item['files'] for n in extras for item in catalog):
        report.append('An older release included an added path. Check for a ZIP overlay.')
    if incomplete:
        report.append('Incomplete scan (unreadable or linked): ' + ', '.join(incomplete))

    try:
        updater = json.loads((dcs / 'autoupdate.cfg').read_text(encoding='utf-8-sig'))
        dcs_version = updater.get('version') if isinstance(updater, dict) else None
    except (OSError, ValueError):
        dcs_version = None
    if not isinstance(dcs_version, str) or not re.fullmatch(r'[0-9]+(?:\.[0-9]+)+', dcs_version):
        dcs_version = None
    report.append(f'DCS version: {dcs_version or "Unreported"}')
    mismatches = None
    try:
        if reference is bundled:
            config = json.loads(bundled_requirements)
        else:
            path = profile / requirements
            regular_tree(path, recursive=False)
            data = path.read_bytes()
            if native_patch.sha(data) != expected.get(requirements):
                raise ValueError('The installed DCS requirements file differs from the release.')
            config = json.loads(data)
        report.append(f'Helper expects DCS: {config["version"]}')
        mismatches = check_dcs(dcs, config)
    except (OSError, ValueError):
        report.append('Helper compatibility: unavailable. Check the Hornet installation and DCS requirements file.')
    else:
        report.append('Helper compatibility: binaries differ' if mismatches else
                      'Helper compatibility: binaries match')
        report.extend('  ' + name for name in mismatches)
        if mismatches:
            report.append('The helper is off for this DCS build. Reinstalling the same version will not restore the connection.')
    return dict(ok=bool(installed and matched == len(expected) and not extras and not incomplete and mismatches == []),
                message='\n'.join(report), installed_commit=installed['source_commit'] if installed else None,
                bundled_commit=bundled['source_commit'], matched=matched, total=len(expected),
                differences=differences, added_count=len(extras), incomplete_roots=incomplete,
                binary_mismatches=mismatches), sorted(extras)


def local_report(dcs, profile, result, extras):
    return '\n'.join([f'Profile: {profile}', f'DCS folder: {dcs}', result['message'],
                       *(['Added files (omitted from Copy Results):', *extras] if extras else [])])


def verify_installation(dcs, profile, archive):
    return local_report(dcs, profile, *verification_result(dcs, profile, archive))


def perform(action, dcs, profile, archive, request_elevation=False, receipt_dir=None, preview=False):
    native_patch.ensure_closed()
    dcs, profile = selected_folders(dcs, profile)
    regular_tree(profile / 'Mods/aircraft', recursive=False)
    regular_tree(profile / 'Liveries/F-23B', recursive=False)
    state = receipt_dir if receipt_dir is not None else receipt_directory(profile)
    regular_tree(state)
    legacy_state = profile / STATE
    regular_tree(legacy_state)
    receipt_path = state / 'receipt.json'
    legacy_receipt = legacy_state / 'receipt.json'
    if receipt_path.exists() and legacy_receipt.exists():
        raise ValueError('Two F-23B installation records exist; preserve them before continuing.')
    active_receipt = receipt_path if receipt_path.exists() else legacy_receipt
    receipt = json.loads(active_receipt.read_text()) if active_receipt.is_file() else None
    if legacy_state.exists() and not legacy_receipt.is_file():
        raise ValueError('An incomplete installation record exists at ' + str(legacy_state))
    if receipt and receipt['profile'] != str(profile):
        raise ValueError('This installation belongs to a different Saved Games profile')
    if receipt and receipt.get('dcs_root') != str(dcs) and receipt['source_commit'] == LEGACY_RELEASE:
        raise ValueError('Remove the legacy installation with its original DCS folder first.')
    if receipt:
        receipt['files'] = {('Mods/aircraft/' + n if n.split('/')[0] in MODULES else n): h
                            for n, h in receipt['files'].items()}
        payload_roots(receipt['files'])
    work_parent = Path(tempfile.gettempdir()).resolve() if preview else profile
    work = Path(tempfile.mkdtemp(prefix='.f23b-setup-', dir=work_parent))
    moved, installed = [], []
    cleanup, game_done = True, False
    receipt_before = receipt_path.read_bytes() if receipt_path.is_file() else None
    changes = []
    try:
        package = work / 'package'
        package.mkdir()
        release = unpack(archive, package)
        files = dict(release['files'])
        files[MANIFEST] = native_patch.sha((package / MANIFEST).read_bytes())
        new_roots = payload_roots(files)
        catalog_path = package / DOCS / 'known-installations.json'
        catalog = json.loads(catalog_path.read_text())['releases'] if catalog_path.exists() else []
        candidates = [dict(source_commit=release['corresponding_source_commit'], files=files)] + catalog
        known = {r['source_commit'] for r in candidates} | {
            LEGACY_RELEASE, HOOK_RELEASE, SEPTEMBER_29_RELEASE, OCTOBER_1_RELEASE, OCTOBER_3_RELEASE, V14_RELEASE}
        if receipt and receipt['source_commit'] not in known:
            raise ValueError('Remove the previous release with its original installer before changing releases')
        if receipt is None and any((profile / n).exists() for n in new_roots):
            receipt = manual_install(profile, candidates)
        if action == 'remove' and receipt is None:
            raise ValueError('No F-23B installation was found in that profile.')
        old_files = receipt['files'] if receipt else {}
        old_roots = payload_roots(old_files)
        roots = old_roots | new_roots if action == 'install' else old_roots
        current = installed_files(profile, roots)
        added = current.keys() - old_files.keys()
        altered = [name for name, digest in current.items()
                   if name in old_files and digest != old_files[name]]
        if added and receipt is None:
            raise ValueError(UNMANAGED)
        if added or altered:
            raise ValueError('\n\n'.join(
                ([added_file_notice(added, catalog)] if added else [])
                + ([changed_file_notice(profile, altered)] if altered else [])))
        mismatches = []
        if action == 'install':
            mismatches = check_dcs(dcs, json.loads((package / DOCS / 'dcs-requirements.json').read_text()))
        changes = native_patch.legacy_changes(dcs, allow_newer=True) + cockpit_changes(dcs)
        if preview:
            incoming = files if action == 'install' else {}
            operation = 'Install / Repair' if incoming else 'Remove'
            build = release['corresponding_source_commit'] if incoming else receipt['source_commit']
            return (f'{operation} F-23B ({build[:12]})?\n\nProfile: {profile}\nDCS: {dcs}\n\n'
                    f'Files to add: {len(incoming.keys() - current.keys())}\n'
                    f'Files to replace: {len(incoming.keys() & current.keys())}\n'
                    f'Files to remove: {len(current.keys() - incoming.keys())}\n'
                    f'Legacy DCS files to restore: {len(changes)}\n'
                    'Controls, missions and unrelated liveries stay in place.'
                    + ('\nHelper unavailable for this DCS build.' if mismatches else ''))
        if request_elevation and changes and not is_admin():
            raise ElevationRequired('Earlier F-23B game-file changes require administrator permission to remove.')
        if changes:
            recovery = {}
            for index, (target, before, after) in enumerate(changes):
                filename = f'previous-game-{index}.bin'
                (work / filename).write_bytes(before)
                recovery[filename] = dict(path=str(target), before=native_patch.sha(before),
                                          after=native_patch.sha(after))
            (work / 'game-files.json').write_text(json.dumps(recovery, indent=2), encoding='utf-8')
        # All paths, inventory, native restorations, and adoption checks precede mutation.
        if receipt_before is not None:
            (work / 'previous-receipt.json').write_bytes(receipt_before)
        try:
            for index, name in enumerate(sorted(roots)):
                target = profile / name
                if target.exists():
                    backup = work / ('previous-' + str(index))
                    target.rename(backup)
                    moved.append((backup, target))
            if legacy_state.exists():
                backup = work / 'previous-legacy-record'
                legacy_state.rename(backup)
                moved.append((backup, legacy_state))
            if action == 'install':
                for name in sorted(new_roots):
                    target = profile / name
                    target.parent.mkdir(parents=True, exist_ok=True)
                    (package / name).rename(target)
                    installed.append(target)
            native_patch.transact(changes)
            game_done = True
            if action == 'install':
                record = dict(layout=2, dcs_root=str(dcs), profile=str(profile),
                              source_commit=release['corresponding_source_commit'], files=files)
                state.mkdir(parents=True, exist_ok=True)
                native_patch.atomic_write(receipt_path, (json.dumps(record, indent=2) + '\n').encode())
            elif receipt_path.exists():
                receipt_path.unlink()
                if not any(state.iterdir()):
                    state.rmdir()
        except Exception as cause:
            cleanup = False
            failures = []
            if game_done:
                failures.extend(native_patch.rollback(changes))
            blocked = set()
            for index, target in enumerate(reversed(installed)):
                destination = work / ('failed-' + str(index))
                try:
                    target.rename(destination)
                except Exception as exc:
                    blocked.add(target)
                    failures.append(f'Move new installation from {target} to {destination}: {exc}')
            for backup, target in reversed(moved):
                if target in blocked:
                    failures.append(f'Cannot restore {backup} to occupied path {target}')
                    continue
                try:
                    target.parent.mkdir(parents=True, exist_ok=True)
                    backup.rename(target)
                except Exception as exc:
                    failures.append(f'Restore {backup} to {target}: {exc}')
            try:
                if receipt_before is not None:
                    state.mkdir(parents=True, exist_ok=True)
                    native_patch.atomic_write(receipt_path, receipt_before)
                elif receipt_path.exists():
                    receipt_path.unlink()
            except Exception as exc:
                failures.append(f'Restore installation record at {receipt_path}: {exc}')
            if failures or isinstance(cause, native_patch.RollbackIncomplete):
                raise RuntimeError(
                    f'Setup failed: {cause}\nRollback incomplete. Recovery files kept in {work}\n'
                    + '\n'.join(failures)) from cause
            cleanup = True
            raise
    finally:
        if cleanup:
            if not work.resolve().is_relative_to(work_parent):
                raise ValueError('Refusing cleanup outside the selected profile')
            shutil.rmtree(work, ignore_errors=True)
    game = (' Earlier F-23B changes to DCS game files were removed.' if changes
            else ' No DCS game files were changed.')
    if action == 'remove':
        return 'F-23B removed. Your controls, missions and unrelated liveries were kept.' + (game if changes else '')
    status = (' ' + CONNECTION_OFF) if mismatches else ' Weapon and radar connection: compatible.'
    return f'F-23B {RELEASE_VERSION} installed.' + game + status + ' Start DCS and select an F-23B Quick Start mission.'


def elevated_action(action, dcs, profile):
    """Relaunch only a fully checked legacy cleanup, retaining the selected user receipt path."""
    import ctypes
    from ctypes import wintypes
    class ExecuteInfo(ctypes.Structure):
        _fields_ = [('cbSize', wintypes.DWORD), ('fMask', wintypes.ULONG),
                    ('hwnd', wintypes.HWND), ('lpVerb', wintypes.LPCWSTR),
                    ('lpFile', wintypes.LPCWSTR), ('lpParameters', wintypes.LPCWSTR),
                    ('lpDirectory', wintypes.LPCWSTR), ('nShow', ctypes.c_int),
                    ('hInstApp', wintypes.HINSTANCE), ('lpIDList', ctypes.c_void_p),
                    ('lpClass', wintypes.LPCWSTR), ('hkeyClass', wintypes.HKEY),
                    ('dwHotKey', wintypes.DWORD), ('hIcon', wintypes.HANDLE),
                    ('hProcess', wintypes.HANDLE)]
    with tempfile.TemporaryDirectory(prefix='f23b-elevation-') as temp:
        result_path = Path(temp) / 'result.json'
        params = ([] if getattr(sys, 'frozen', False) else [str(Path(__file__).resolve())])
        params += ['--action', action, '--dcs-root', str(dcs), '--profile', str(profile),
                   '--result', str(result_path), '--receipt-directory', str(receipt_directory(profile))]
        info = ExecuteInfo()
        info.cbSize, info.fMask = ctypes.sizeof(info), 0x40
        info.lpVerb, info.lpFile = 'runas', sys.executable
        info.lpParameters, info.nShow = subprocess.list2cmdline(params), 0
        shell = ctypes.WinDLL('shell32', use_last_error=True)
        shell.ShellExecuteExW.argtypes = [ctypes.POINTER(ExecuteInfo)]
        shell.ShellExecuteExW.restype = wintypes.BOOL
        if not shell.ShellExecuteExW(ctypes.byref(info)):
            raise ValueError('Administrator permission was declined; no installation files were changed.')
        kernel = ctypes.WinDLL('kernel32', use_last_error=True)
        kernel.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
        kernel.CloseHandle.argtypes = [wintypes.HANDLE]
        try:
            while kernel.WaitForSingleObject(info.hProcess, 500) == 0x102:
                pass
        finally:
            kernel.CloseHandle(info.hProcess)
        if not result_path.is_file():
            raise ValueError('The elevated setup did not return a result; run setup again to check the installation.')
        result = json.loads(result_path.read_text())
        if not result['ok']:
            raise ValueError(result['message'])
        return result['message']


def defaults():
    profile = Path.home() / 'Saved Games/DCS'
    dcs = ''
    if os.name == 'nt':
        import winreg
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER,
                                r'Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders') as key:
                saved = Path(os.path.expandvars(winreg.QueryValueEx(key, '{4C5C32FF-BB9D-43B0-B5B4-2D72E54EAAA4}')[0]))
                profiles = [saved / n for n in ('DCS', 'DCS.openbeta') if (saved / n).is_dir()]
                profile = profiles[0] if profiles else saved / 'DCS'
        except OSError:
            pass
        for key_name in (r'Software\Eagle Dynamics\DCS World', r'Software\Eagle Dynamics\DCS World OpenBeta'):
            try:
                with winreg.OpenKey(winreg.HKEY_CURRENT_USER, key_name) as key:
                    dcs = winreg.QueryValueEx(key, 'Path')[0]
                    break
            except OSError:
                pass
    return dcs, str(profile)


def discover_profiles(saved):
    return sorted(str(path) for path in saved.glob('DCS*')
                  if (path.name.upper() == 'DCS' or path.name.upper().startswith('DCS.'))
                  and any((path / marker).is_dir() for marker in ('Config', 'Logs')))


def show_copyable_text(root, title, report, copy_label='Copy Results', copy_text=None):
    import tkinter as tk
    from tkinter import ttk

    dialog = tk.Toplevel(root)
    dialog.title(title)
    dialog.transient(root)
    dialog.rowconfigure(0, weight=1)
    dialog.columnconfigure(0, weight=1)
    text = tk.Text(dialog, width=84, height=18, wrap='word', padx=10, pady=8)
    scroll = ttk.Scrollbar(dialog, orient='vertical', command=text.yview)
    text.configure(yscrollcommand=scroll.set)
    text.grid(row=0, column=0, sticky='nsew')
    scroll.grid(row=0, column=1, sticky='ns')
    text.insert('1.0', report)
    text.configure(state='disabled')

    def copy():
        root.clipboard_clear()
        root.clipboard_append(report if copy_text is None else copy_text)
        copy_button.configure(text='Copied')

    actions = ttk.Frame(dialog, padding=8)
    actions.grid(row=1, column=0, columnspan=2, sticky='e')
    copy_button = ttk.Button(actions, text=copy_label, command=copy)
    copy_button.pack(side='left', padx=(0, 8))
    ttk.Button(actions, text='Close', command=dialog.destroy).pack(side='left')


def welcome_text(archive):
    with zipfile.ZipFile(archive) as package:
        version = json.loads(package.read(DOCS + '/dcs-requirements.json'))['version']
    return ('Requires an installed, activated F/A-18C Hornet. Close DCS before installing, '
            f'repairing or removing. The helper expects DCS {version}. Use Verify Install '
            'to check compatibility.\n\n'
            f'Installs the same files as F-23B-{RELEASE_VERSION}.zip. Administrator permission '
            'is requested only to remove game-file changes from earlier releases.')


def gui(archive):
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
    import threading
    import queue

    root = tk.Tk()
    root.title('F-23B Setup')
    root.resizable(False, False)
    frame = ttk.Frame(root, padding=24)
    frame.grid()
    ttk.Label(frame, text='F-23B Black Widow II', font=('Segoe UI', 18, 'bold')).grid(row=0, column=0, columnspan=2, sticky='w')
    ttk.Label(frame, text=f'{RELEASE_VERSION} | Aircraft, weapons and ten liveries', padding=(0, 6, 0, 14)).grid(row=1, column=0, columnspan=2, sticky='w')
    entries = []
    for row, (label, value) in enumerate(zip(('DCS game folder', 'Saved Games DCS profile'), defaults())):
        ttk.Label(frame, text=label).grid(row=2 + row * 2, column=0, sticky='w')
        entry = (ttk.Combobox(frame, width=63, values=discover_profiles(Path(value).parent))
                 if row else ttk.Entry(frame, width=65))
        entry.insert(0, value)
        entry.grid(row=3 + row * 2, column=0, pady=(4, 12))
        def browse(field=entry):
            folder = filedialog.askdirectory(parent=root, title='Select folder')
            if folder:
                field.delete(0, tk.END)
                field.insert(0, folder)
        ttk.Button(frame, text='Browse...', command=browse).grid(row=3 + row * 2, column=1, padx=(10, 0), pady=(4, 12))
        entries.append(entry)
    ttk.Label(frame, wraplength=550, text=welcome_text(archive)).grid(row=6, column=0, columnspan=2, sticky='w', pady=(0, 18))
    status = tk.StringVar(value='Ready. No separate Python installation is needed.')
    ttk.Label(frame, textvariable=status, wraplength=550).grid(row=8, column=0, columnspan=2, sticky='w', pady=(16, 0))
    results = queue.Queue()
    busy = False

    def campaign_setup():
        try:
            with zipfile.ZipFile(archive) as package:
                guide = package.read(DOCS + '/docs/CAMPAIGNS.md').decode('utf-8')
        except (OSError, ValueError, KeyError, zipfile.BadZipFile) as exc:
            messagebox.showerror('Campaign Setup', str(exc), parent=root)
            return
        show_copyable_text(root, 'F-23B Campaign Setup', guide, 'Copy Guide')

    def finish():
        nonlocal busy
        try:
            action, ok, text, paths, copy_text = results.get_nowait()
        except queue.Empty:
            root.after(100, finish)
            return
        busy = False
        for button in buttons:
            button.config(state='normal')
        if action.startswith('preview-') and ok:
            status.set('No changes made.')
            if messagebox.askyesno('Review F-23B changes', text, parent=root):
                start(action.removeprefix('preview-'), paths)
        elif action == 'verify' and ok:
            status.set('Installation check complete. Copy Results omits local paths and added filenames.')
            show_copyable_text(root, 'F-23B Install Verification', text, copy_text=copy_text)
        else:
            status.set(text if ok else 'Setup did not complete. See the message for details.')
            (messagebox.showinfo if ok else messagebox.showerror)('F-23B Setup', text, parent=root)
    def start(action, approved=None):
        nonlocal busy
        paths = approved or [e.get().strip() for e in entries]
        if action != 'update' and not all(paths):
            messagebox.showerror('F-23B Setup', 'Select both folders first.', parent=root)
            return
        if not approved and action in ('install', 'remove'):
            action = 'preview-' + action
        busy = True
        for button in buttons:
            button.config(state='disabled')
        status.set({'update': 'Checking for updates...',
                    'preview-install': 'Checking installation...', 'preview-remove': 'Checking removal...',
                    'install': 'Installing the F-23B...', 'remove': 'Removing the F-23B...',
                    'verify': 'Verifying the selected installation...'}[action])
        def worker():
            dcs, profile = map(Path, paths)
            try:
                if action == 'update':
                    from release_update import check_for_update
                    message = check_for_update(RELEASE_VERSION)
                elif action == 'verify':
                    result, extras = verification_result(dcs, profile, archive)
                    message = local_report(dcs, profile, result, extras)
                elif action.startswith('preview-'):
                    message = perform(action.removeprefix('preview-'), dcs, profile, archive, preview=True)
                else:
                    try:
                        message = perform(action, dcs, profile, archive, request_elevation=True)
                    except ElevationRequired:
                        message = elevated_action(action, dcs, profile)
                results.put((action, True, message, paths, result['message'] if action == 'verify' else None))
            except Exception as exc:
                results.put((action, False, str(exc), paths, None))
        threading.Thread(target=worker, daemon=True).start()
        root.after(100, finish)
    actions = ttk.Frame(frame)
    actions.grid(row=7, column=0, columnspan=2, sticky='ew')
    install = ttk.Button(actions, text='Install / Repair', command=lambda: start('install'))
    verify = ttk.Button(actions, text='Verify Install', command=lambda: start('verify'))
    campaigns = ttk.Button(actions, text='Campaign Setup', command=campaign_setup)
    remove = ttk.Button(actions, text='Remove', command=lambda: start('remove'))
    update = ttk.Button(actions, text='Check for updates', command=lambda: start('update'))
    buttons = (install, verify, campaigns, update, remove)
    install.pack(side='left')
    verify.pack(side='left', padx=10)
    campaigns.pack(side='left')
    update.pack(side='left', padx=10)
    remove.pack(side='right')
    root.protocol('WM_DELETE_WINDOW', lambda: None if busy else root.destroy())
    root.mainloop()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--action', choices=('install', 'remove', 'verify'))
    parser.add_argument('--dcs-root', type=Path)
    parser.add_argument('--profile', type=Path)
    parser.add_argument('--result', type=Path)
    parser.add_argument('--receipt-directory', type=Path, help=argparse.SUPPRESS)
    args = parser.parse_args()
    archive = Path(__file__).resolve().parent / 'payload.zip'
    if not args.action:
        gui(archive)
        return
    if not args.dcs_root or not args.profile or not args.result:
        parser.error('Automated setup requires --dcs-root, --profile and --result')
    if args.action == 'verify':
        output = args.result.resolve()
        if any(output.is_relative_to(p.resolve()) for p in (args.profile, args.dcs_root)):
            parser.error('Choose a new result file outside the game and profile folders')
        try:
            result, _ = verification_result(args.dcs_root, args.profile, archive)
        except (OSError, ValueError, KeyError, zipfile.BadZipFile):
            result = dict(ok=False, message='Verification failed. Check the selected folders and Setup package.')
        try:
            with args.result.open('x', encoding='utf-8') as stream:
                json.dump(result, stream, indent=2)
        except OSError:
            parser.error('Choose a writable, new result file')
        sys.exit(0 if result['ok'] else 1)
    try:
        message = perform(args.action, args.dcs_root, args.profile, archive, receipt_dir=args.receipt_directory)
        result = dict(ok=True, message=message)
    except Exception as exc:
        result = dict(ok=False, message=str(exc))
    args.result.write_text(json.dumps(result, indent=2), encoding='utf-8')
    sys.exit(0 if result['ok'] else 1)


if __name__ == '__main__':
    main()
