# SPDX-License-Identifier: MIT
"""Installation transactions use temporary game/profile fixtures only."""
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import setup_f23b as setup
import test_native_installer as native_tests
installer = native_tests.installer


class SetupTests(unittest.TestCase):
    def setUp(self):
        native_tests.NativeInstallerTests.setUp(self)
        self.profile = self.dcs.parent / 'Saved Games/DCS'
        (self.profile / 'Config').mkdir(parents=True)
        (self.profile / 'Config/controls.txt').write_bytes(b'preserved controls')
        (self.profile / 'Missions').mkdir()
        (self.profile / 'Missions/owner.miz').write_bytes(b'preserved mission')
        for module in setup.MODULES:
            entry = self.package / module / 'entry.lua'
            entry.parent.mkdir(parents=True, exist_ok=True)
            entry.write_bytes(b'fixture aircraft')
        self.cockpit = self.dcs / setup.COCKPIT_SCRIPT
        self.cockpit.parent.mkdir(parents=True, exist_ok=True)
        self.cockpit.write_bytes(b'fixture cockpit')
        (self.package / 'dcs-requirements.json').write_text(json.dumps(dict(
            version='fixture', binaries={'Mods/aircraft/FA-18C/bin/FA18C.dll': installer.sha(b'fixture')})))
        files = {('Mods/aircraft/' + p.relative_to(self.package).as_posix()): p.read_bytes()
                 for p in self.package.rglob('*') if p.is_file()
                 and p.relative_to(self.package).parts[0] in setup.MODULES}
        self.old_files = {n: installer.sha(b) for n, b in files.items()}
        files['Liveries/F-23B/F-23B Test/description.lua'] = b'fixture livery'
        files['Liveries/F-23B/F-23B Test/skin.dds'] = b'fixture texture'
        files[setup.DOCS + '/dcs-requirements.json'] = (self.package / 'dcs-requirements.json').read_bytes()
        files[setup.DOCS + '/LICENSE'] = b'fixture license'
        for card in setup.MANAGED_PAGES:
            files[card] = b'fixture quick reference'
        files[setup.DOCS + '/known-installations.json'] = json.dumps({'releases': [
            {'source_commit': setup.OCTOBER_3_RELEASE, 'files': self.old_files}]}).encode()
        release = dict(name='F-23B-' + setup.RELEASE_VERSION,
                       files={n: installer.sha(b) for n, b in files.items()},
                       corresponding_source_commit='fixture')
        files[setup.MANIFEST] = json.dumps(release).encode()
        self.payload_files = files
        self.archive = self.dcs.parent / 'payload.zip'
        with zipfile.ZipFile(self.archive, 'w') as z:
            for name, data in files.items():
                z.writestr(name, data)
        self.state = self.dcs.parent / 'setup-state'
        for p in (patch.object(setup, 'native_patch', installer), patch.object(installer, 'ensure_closed'),
                  patch.object(setup, 'receipt_directory', return_value=self.state)):
            p.start()
            self.addCleanup(p.stop)

    def setup_action(self, action):
        return setup.perform(action, self.dcs, self.profile, self.archive)

    def run_action(self, action):
        return installer.run(action, self.dcs, self.package)

    def test_welcome_and_verify_use_bundled_requirements(self):
        self.assertIn('expects DCS fixture', setup.welcome_text(self.archive))
        self.assertIn('Helper expects DCS: fixture',
                      setup.verify_installation(self.dcs, self.profile, self.archive))

    def test_nested_failure_keeps_originals_and_reverses_other_writes(self):
        paths = [self.dcs / f'target-{i}' for i in range(3)]
        changes = [(path, path.name.encode(), b'changed') for path in paths]
        for path, before, _ in changes:
            path.write_bytes(before)
        write = installer.atomic_write

        def fail_write(path, data):
            if path == paths[2]:
                raise OSError('third write failed')
            if path == paths[1] and data != b'changed':
                raise OSError('second reversal failed')
            write(path, data)

        with patch.object(installer, 'legacy_changes', return_value=changes), \
                patch.object(installer, 'atomic_write', fail_write):
            with self.assertRaises(RuntimeError) as error:
                self.setup_action('install')
        work, = self.profile.glob('.f23b-setup-*')
        for detail in (work, paths[1], paths[2], 'third write failed', 'second reversal failed'):
            self.assertIn(str(detail), str(error.exception))
        self.assertEqual([p.read_bytes() for p in paths], [b'target-0', b'changed', b'target-2'])
        self.assertFalse((self.profile / 'Mods/aircraft/F-23B').exists())
        recovery = json.loads((work / 'game-files.json').read_text())
        for filename, record in recovery.items():
            self.assertEqual((work / filename).read_bytes(), Path(record['path']).name.encode())
        self.assertEqual(len(recovery), 3)

    def test_verify_manual_install_is_read_only(self):
        with zipfile.ZipFile(self.archive) as package:
            package.extractall(self.profile)
        (self.dcs / 'autoupdate.cfg').write_text('{"version": "2.9.33"}')
        self.cockpit.write_bytes(b'fixture cockpit' + setup.HOOK)
        fixture = self.dcs.parent
        before = {p: p.read_bytes() for p in fixture.rglob('*') if p.is_file()}
        with patch.object(installer, 'ensure_closed', side_effect=AssertionError):
            report = setup.verify_installation(self.dcs, self.profile, self.archive)
        self.assertIn(f'Profile: {self.profile}', report)
        self.assertIn(f'Installed release: F-23B-{setup.RELEASE_VERSION}', report)
        self.assertIn(f'Files match: {len(self.payload_files)}/{len(self.payload_files)}', report)
        self.assertIn('DCS version: 2.9.33\nHelper expects DCS: fixture', report)
        self.assertIn('Helper compatibility: binaries match', report)
        self.assertEqual({p: p.read_bytes() for p in fixture.rglob('*') if p.is_file()}, before)
        self.assertFalse(self.state.exists())

    def test_verify_cli_reports_managed_extras_without_private_data(self):
        self.setup_action('install')
        def verify(name, code):
            output = self.dcs.parent / name
            args = ['setup', '--action', 'verify', '--dcs-root', str(self.dcs),
                    '--profile', str(self.profile), '--result', str(output)]
            with patch.object(setup, '__file__', str(self.archive.parent / 'setup_f23b.py')), \
                    patch.object(sys, 'argv', args), self.assertRaises(SystemExit) as error:
                setup.main()
            self.assertEqual(error.exception.code, code)
            return json.loads(output.read_text())

        for name in ('Kneeboard/F-23B/private.jpg', 'Liveries/F-23B/Owner/private.dds'):
            path = self.profile / name
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_bytes(b'preserve')
        self.assertTrue(verify('good.json', 0)['ok'])
        for root in ('Mods/aircraft/F-23B', setup.DOCS, 'Liveries/F-23B/F-23B Test'):
            (self.profile / root / 'personal.txt').write_bytes(b'preserve')
        (self.dcs / 'autoupdate.cfg').write_text(json.dumps({'version': str(self.profile)}))
        before = self.profile_hashes()
        result = verify('extra.json', 1)
        self.assertFalse(result['ok'])
        self.assertEqual(result['added_count'], 3)
        self.assertNotIn('personal.txt', str(result))
        self.assertNotIn(str(self.profile), str(result['message']))
        self.assertIn('personal.txt', setup.verify_installation(self.dcs, self.profile, self.archive))
        self.assertEqual(before, self.profile_hashes())

    def test_verify_same_version_build_and_stale_zip_inventory(self):
        with zipfile.ZipFile(self.archive) as package:
            package.extractall(self.profile)
        stale = setup.DOCS + '/config/licensing/liveries-v1.4.json'
        path = self.profile / stale
        path.parent.mkdir(parents=True)
        path.write_bytes(b'previous inventory')
        files = dict(self.payload_files)
        old = dict(name='F-23B-' + setup.RELEASE_VERSION, source_commit='older',
                   files={n: installer.sha(b) for n, b in files.items()})
        old['files'][stale] = installer.sha(path.read_bytes())
        catalog = setup.DOCS + '/known-installations.json'
        files[catalog] = json.dumps({'releases': [old]}).encode()
        manifest = json.loads(files[setup.MANIFEST])
        manifest['files'][catalog] = installer.sha(files[catalog])
        files[setup.MANIFEST] = json.dumps(manifest).encode()
        with zipfile.ZipFile(self.archive, 'w') as package:
            for name, data in files.items():
                package.writestr(name, data)
        result, extras = setup.verification_result(self.dcs, self.profile, self.archive)
        self.assertTrue(result['ok'])
        self.assertEqual((result['installed_commit'], result['bundled_commit']), ('older', 'fixture'))
        self.assertEqual(extras, [])
        with zipfile.ZipFile(self.archive) as package:
            package.extractall(self.profile)
        result, extras = setup.verification_result(self.dcs, self.profile, self.archive)
        self.assertFalse(result['ok'])
        self.assertEqual(extras, [stale])
        self.assertIn('ZIP overlay', result['message'])
        with self.assertRaisesRegex(ValueError, 'ZIP overlay'):
            self.setup_action('install')
        self.assertEqual(path.read_bytes(), b'previous inventory')

    def test_preview_and_profile_discovery(self):
        custom = self.profile.parent / 'DCS.Custom'
        (custom / 'Logs').mkdir(parents=True)
        (self.profile.parent / 'DCS.Other').mkdir()
        self.assertEqual(setup.discover_profiles(self.profile.parent), [str(self.profile), str(custom)])
        for action, verb in [('install', 'add'), ('remove', 'remove')]:
            before = self.profile_hashes()
            preview = setup.perform(action, self.dcs, self.profile, self.archive, preview=True)
            self.assertIn(f'Files to {verb}: {len(self.payload_files)}', preview)
            self.assertEqual(before, self.profile_hashes())
            self.assertEqual(self.state.exists(), action == 'remove')
            self.setup_action(action)

    def test_verify_reports_missing_modified_and_mismatched_binaries(self):
        self.setup_action('install')
        modified = 'Mods/aircraft/F-23B/entry.lua'
        missing = 'Mods/aircraft/F-23B-Player/entry.lua'
        hornet = 'Mods/aircraft/FA-18C/bin/FA18C.dll'
        (self.profile / modified).write_bytes(b'personal changes')
        (self.profile / missing).unlink()
        (self.dcs / hornet).write_bytes(b'different DCS build')
        record = (self.state / 'receipt.json').read_bytes()
        report = setup.verify_installation(self.dcs, self.profile, self.archive)
        self.assertIn('Missing: 1\n  ' + missing, report)
        self.assertIn('Modified: 1\n  ' + modified, report)
        self.assertIn('Helper compatibility: binaries differ\n  ' + hornet, report)
        self.assertEqual((self.profile / modified).read_bytes(), b'personal changes')
        self.assertFalse((self.profile / missing).exists())
        self.assertEqual((self.state / 'receipt.json').read_bytes(), record)

    def test_verify_handles_empty_profile(self):
        report = setup.verify_installation(self.dcs, self.profile, self.archive)
        self.assertIn('Installed release: unknown', report)
        self.assertIn(f'Files match: 0/{len(self.payload_files)}', report)
        self.assertIn(f'Missing: {len(self.payload_files)}', report)

    def test_setup_owns_only_the_supplied_kneeboard_page(self):
        page = self.profile / setup.KNEEBOARD_PAGE
        page.parent.mkdir(parents=True)
        personal = page.with_name('Personal Checklist.png')
        personal.write_bytes(b'personal checklist')

        page.write_bytes(b'custom page using the supplied filename')
        with self.assertRaisesRegex(ValueError, 'Move the existing'):
            self.setup_action('install')
        self.assertEqual(page.read_bytes(), b'custom page using the supplied filename')
        page.unlink()

        for _ in range(2):
            self.setup_action('install')
            for card in setup.MANAGED_PAGES:
                self.assertEqual((self.profile / card).read_bytes(), self.payload_files[card])
            self.assertEqual(personal.read_bytes(), b'personal checklist')
        self.setup_action('remove')
        for card in setup.MANAGED_PAGES:
            self.assertFalse((self.profile / card).exists())
        self.assertEqual(personal.read_bytes(), b'personal checklist')

    def test_complete_install_repair_remove_preserves_user_files(self):
        pin = Path(__file__).resolve().parents[2] / 'config/releases' / f'release-{setup.RELEASE_VERSION}.json'
        self.assertEqual(json.loads(pin.read_text())['name'], 'F-23B-' + setup.RELEASE_VERSION)
        self.setup_action('install')
        record = self.state / 'receipt.json'
        scenarios = [('fixture', 'Mods/aircraft/F-23B/entry.lua'),
                     ('fixture', 'Liveries/F-23B/F-23B Test/description.lua'),
                     (setup.V14_RELEASE, 'Mods/aircraft/F-23B/entry.lua'),
                     (setup.V14_RELEASE, 'Liveries/F-23B/F-23B Test/description.lua')]
        for source, name in scenarios:
            with self.subTest(source=source, name=name):
                receipt = json.loads(record.read_text())
                receipt['source_commit'] = source
                record.write_text(json.dumps(receipt))
                target = self.profile / name
                original = target.read_bytes()
                target.write_bytes(b'personal changes')
                for action in ('install', 'remove'):
                    before = record.read_bytes()
                    with self.assertRaisesRegex(ValueError, 'Move this changed file to a backup'):
                        self.setup_action(action)
                    self.assertEqual(target.read_bytes(), b'personal changes')
                    self.assertEqual(record.read_bytes(), before)
                target.unlink()
                self.setup_action('install')
                self.assertEqual(target.read_bytes(), original)

        target = self.profile / 'Mods/aircraft/F-23B/entry.lua'
        target.unlink()
        self.setup_action('install')
        self.assertEqual(target.read_bytes(), b'fixture aircraft')
        # This release adds nothing to the DCS game folder.
        self.assertEqual(self.cockpit.read_bytes(), b'fixture cockpit')
        for kind, path in self.targets.items():
            self.assertEqual(path.read_bytes(), self.bases[kind])
        self.setup_action('remove')
        for module in setup.MODULES:
            self.assertFalse((self.profile / 'Mods/aircraft' / module).exists())
        self.assertFalse((self.state).exists())
        self.assertEqual(self.cockpit.read_bytes(), b'fixture cockpit')
        for kind, path in self.targets.items():
            self.assertEqual(path.read_bytes(), self.bases[kind])
        self.assertEqual((self.profile / 'Config/controls.txt').read_bytes(), b'preserved controls')
        self.assertEqual((self.profile / 'Missions/owner.miz').read_bytes(), b'preserved mission')

    def test_unsupported_game_rolls_back_new_modules(self):
        self.targets['ir'].write_bytes(b'F23B unknown legacy changes')
        with self.assertRaises(ValueError):
            self.setup_action('install')
        self.assertFalse((self.profile / 'Mods/aircraft/F-23B').exists())
        self.assertFalse((self.state).exists())
        self.assertEqual(self.targets['radar'].read_bytes(), self.bases['radar'])

    def test_repair_after_dcs_update_preserves_native_files(self):
        self.setup_action('install')
        before = (self.state / 'receipt.json').read_bytes()
        self.targets['ir'].write_bytes(b'updated by DCS')
        self.setup_action('install')
        self.assertEqual(self.targets['ir'].read_bytes(), b'updated by DCS')
        self.assertEqual((self.state / 'receipt.json').read_bytes(), before)
        self.assertTrue((self.profile / 'Mods/aircraft/F-23B/entry.lua').is_file())

    def test_remove_refusal_restores_module_folders(self):
        self.setup_action('install')
        self.cockpit.write_bytes(self.cockpit.read_bytes() + setup.HOOK + b'changed hook')
        with self.assertRaises(ValueError):
            self.setup_action('remove')
        self.assertTrue((self.profile / 'Mods/aircraft/F-23B/entry.lua').is_file())
        self.assertTrue((self.state / 'receipt.json').is_file())

    def test_unmanaged_install_and_added_files_are_preserved(self):
        folder = self.profile / 'Mods/aircraft/F-23B'
        folder.mkdir(parents=True)
        with self.assertRaisesRegex(ValueError, 'Move the existing'):
            self.setup_action('install')
        folder.rmdir()
        self.setup_action('install')
        added = folder / 'owner.txt'
        added.write_bytes(b'keep me')
        for action in ('install', 'remove'):
            with self.assertRaisesRegex(ValueError, 'added file'):
                self.setup_action(action)
        self.assertEqual(added.read_bytes(), b'keep me')

    def test_every_changed_and_added_file_is_named_at_once(self):
        self.setup_action('install')
        changed = [self.profile / 'Mods/aircraft/F-23B/entry.lua',
                   self.profile / 'Liveries/F-23B/F-23B Test/description.lua']
        added = [self.profile / 'Mods/aircraft/F-23B/owner.txt', self.profile / 'Mods/aircraft/F-23B/notes.txt']
        for path in changed + added:
            path.write_bytes(b'personal changes')
        record = (self.state / 'receipt.json').read_bytes()
        for action in ('install', 'remove'):
            with self.assertRaises(ValueError) as raised:
                self.setup_action(action)
            message = str(raised.exception)
            for path in changed:
                self.assertIn(str(path), message)
            for path in added:
                self.assertIn(path.relative_to(self.profile).as_posix(), message)
            self.assertIn('these changed files', message)
            self.assertIn('these added files', message)
        for path in changed + added:
            self.assertEqual(path.read_bytes(), b'personal changes')
        self.assertEqual((self.state / 'receipt.json').read_bytes(), record)
        many = [f'Mods/aircraft/F-23B/extra-{index:02}.txt' for index in range(setup.LISTED_FILES + 3)]
        self.assertTrue(setup.added_file_notice(many, []).endswith('... and 3 more'))

    def test_upgrade_restores_legacy_missiles_and_replaces_receipt(self):
        self.run_action('install')
        self.setup_action('install')
        record = self.state / 'receipt.json'
        receipt = json.loads(record.read_text())
        receipt['source_commit'] = setup.LEGACY_RELEASE
        record.write_text(json.dumps(receipt))
        self.run_action('install')
        self.setup_action('install')
        self.assertEqual(json.loads(record.read_text())['source_commit'], 'fixture')
        for kind, path in self.targets.items():
            self.assertEqual(path.read_bytes(), self.bases[kind])

    def test_upgrade_from_hook_release_removes_cockpit_connection(self):
        self.setup_action('install')
        record = self.state / 'receipt.json'
        receipt = json.loads(record.read_text())
        receipt['source_commit'] = setup.HOOK_RELEASE
        record.write_text(json.dumps(receipt))
        self.cockpit.write_bytes(b'fixture cockpit' + setup.HOOK)
        message = self.setup_action('install')
        self.assertEqual(self.cockpit.read_bytes(), b'fixture cockpit')
        self.assertIn('Earlier F-23B changes', message)
        self.assertEqual(json.loads(record.read_text())['source_commit'], 'fixture')

    def test_remove_of_hook_release_removes_cockpit_connection(self):
        self.setup_action('install')
        record = self.state / 'receipt.json'
        receipt = json.loads(record.read_text())
        receipt['source_commit'] = setup.HOOK_RELEASE
        record.write_text(json.dumps(receipt))
        self.cockpit.write_bytes(b'fixture cockpit' + setup.HOOK)
        self.setup_action('remove')
        self.assertEqual(self.cockpit.read_bytes(), b'fixture cockpit')
        self.assertFalse((self.profile / 'Mods/aircraft/F-23B').exists())

    def test_upgrade_from_september_29_release_changes_no_game_files(self):
        self.setup_action('install')
        record = self.state / 'receipt.json'
        receipt = json.loads(record.read_text())
        receipt['source_commit'] = setup.SEPTEMBER_29_RELEASE
        record.write_text(json.dumps(receipt))
        message = self.setup_action('install')
        self.assertIn('No DCS game files were changed', message)
        self.assertEqual(json.loads(record.read_text())['source_commit'], 'fixture')
        self.assertEqual(self.cockpit.read_bytes(), b'fixture cockpit')

    def test_remove_of_september_29_release(self):
        self.setup_action('install')
        record = self.state / 'receipt.json'
        receipt = json.loads(record.read_text())
        receipt['source_commit'] = setup.SEPTEMBER_29_RELEASE
        record.write_text(json.dumps(receipt))
        self.setup_action('remove')
        self.assertFalse((self.profile / 'Mods/aircraft/F-23B').exists())

    def test_upgrade_from_october_1_release_changes_no_game_files(self):
        self.setup_action('install')
        record = self.state / 'receipt.json'
        receipt = json.loads(record.read_text())
        receipt['source_commit'] = setup.OCTOBER_1_RELEASE
        record.write_text(json.dumps(receipt))
        message = self.setup_action('install')
        self.assertIn('No DCS game files were changed', message)
        self.assertEqual(json.loads(record.read_text())['source_commit'], 'fixture')
        self.assertEqual(self.cockpit.read_bytes(), b'fixture cockpit')

    def test_remove_of_october_1_release(self):
        self.setup_action('install')
        record = self.state / 'receipt.json'
        receipt = json.loads(record.read_text())
        receipt['source_commit'] = setup.OCTOBER_1_RELEASE
        record.write_text(json.dumps(receipt))
        self.setup_action('remove')
        self.assertFalse((self.profile / 'Mods/aircraft/F-23B').exists())

    def test_unknown_release_is_refused(self):
        self.setup_action('install')
        record = self.state / 'receipt.json'
        receipt = json.loads(record.read_text())
        receipt['source_commit'] = 'another release'
        record.write_text(json.dumps(receipt))
        with self.assertRaisesRegex(ValueError, 'previous release'):
            self.setup_action('install')

    def test_cockpit_write_failure_rolls_back_legacy_restoration_and_modules(self):
        self.run_action('install')
        self.cockpit.write_bytes(b'fixture cockpit' + setup.HOOK)
        before = {kind: path.read_bytes() for kind, path in self.targets.items()}
        original = installer.atomic_write
        def fail_hook(path, data):
            if path == self.cockpit:
                raise OSError('simulated cockpit write failure')
            return original(path, data)
        with patch.object(installer, 'atomic_write', fail_hook):
            with self.assertRaisesRegex(OSError, 'simulated'):
                self.setup_action('install')
        for kind, path in self.targets.items():
            self.assertEqual(path.read_bytes(), before[kind])
        self.assertEqual(self.cockpit.read_bytes(), b'fixture cockpit' + setup.HOOK)
        self.assertFalse((self.state).exists())
        self.assertFalse((self.profile / 'Mods/aircraft/F-23B').exists())

    def test_rollback_continues_after_game_and_profile_failures(self):
        self.setup_action('install')
        receipt = self.state / 'receipt.json'
        original = receipt.read_bytes() + b'\n'
        receipt.write_bytes(original)
        self.cockpit.write_bytes(b'fixture cockpit' + setup.HOOK)
        missing = self.profile / setup.DOCS / 'LICENSE'
        missing.unlink()
        page = self.profile / setup.KNEEBOARD_PAGE
        module = self.profile / 'Mods/aircraft/F-23B'
        write, rename = installer.atomic_write, Path.rename

        def fail_write(path, data):
            if path == self.cockpit and data.endswith(setup.HOOK):
                raise OSError('game restore failed')
            write(path, data)
            if path == receipt and data != original:
                raise OSError('receipt commit failed')

        def fail_rename(source, target):
            if source == page and target.name.startswith('failed-'):
                raise OSError('page locked')
            if target == module and source.name.startswith('previous-'):
                raise OSError('module restore failed')
            return rename(source, target)

        with patch.object(installer, 'atomic_write', fail_write), patch.object(Path, 'rename', fail_rename):
            with self.assertRaises(RuntimeError) as raised:
                self.setup_action('install')
        self.assertFalse(missing.exists())
        self.assertEqual(receipt.read_bytes(), original)
        work, = self.profile.glob('.f23b-setup-*')
        self.assertTrue(list(work.glob('previous-*/entry.lua')))
        self.assertTrue(page.exists())
        self.assertIsInstance(raised.exception.__cause__, OSError)
        for detail in ('receipt commit failed', 'game restore failed', 'page locked',
                       'module restore failed', self.cockpit, module, page, work):
            self.assertIn(str(detail), str(raised.exception))

    def test_failed_receipt_restore_preserves_original_bytes(self):
        self.setup_action('install')
        receipt = self.state / 'receipt.json'
        original = receipt.read_bytes() + b'\n'
        receipt.write_bytes(original)
        write = installer.atomic_write

        def fail_receipt(path, data):
            if data == original:
                raise OSError('restore failed')
            write(path, data)
            raise OSError('commit failed')

        with patch.object(installer, 'atomic_write', fail_receipt):
            with self.assertRaises(RuntimeError) as raised:
                self.setup_action('install')
        work, = self.profile.glob('.f23b-setup-*')
        self.assertEqual((work / 'previous-receipt.json').read_bytes(), original)
        for detail in ('commit failed', 'restore failed', receipt, work):
            self.assertIn(str(detail), str(raised.exception))

    def test_new_dcs_build_installs_with_clear_connection_notice(self):
        (self.dcs / 'Mods/aircraft/FA-18C/bin/FA18C.dll').write_bytes(b'new version')
        message = self.setup_action('install')
        self.assertIn('connection is OFF', message)
        self.assertIn('native Hornet cockpit and radar', message)
        self.assertEqual(self.cockpit.read_bytes(), b'fixture cockpit')
        self.assertTrue((self.state).exists())

    def test_remove_after_game_update_keeps_updated_native_files(self):
        self.setup_action('install')
        self.cockpit.write_bytes(b'new DCS cockpit')
        self.targets['ir'].write_bytes(b'new DCS missile')
        self.setup_action('remove')
        self.assertEqual(self.cockpit.read_bytes(), b'new DCS cockpit')
        self.assertEqual(self.targets['ir'].read_bytes(), b'new DCS missile')

    def profile_hashes(self):
        return {p.relative_to(self.profile).as_posix(): installer.sha(p.read_bytes())
                for p in self.profile.rglob('*') if p.is_file()}

    def test_zip_and_setup_install_identical_profile_files(self):
        with zipfile.ZipFile(self.archive) as z:
            z.extractall(self.profile)
        zip_files = self.profile_hashes()
        message = self.setup_action('install')
        self.assertIn('installed', message)
        self.assertEqual(self.profile_hashes(), zip_files)
        self.assertTrue((self.state / 'receipt.json').is_file())
        self.assertFalse((self.profile / setup.STATE).exists())
        self.setup_action('remove')
        self.assertFalse((self.profile / 'Liveries/F-23B/F-23B Test').exists())
        self.assertFalse((self.profile / setup.DOCS).exists())

    def test_adopt_known_older_manual_installation(self):
        for name in self.old_files:
            target = self.profile / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(self.payload_files[name])
        self.setup_action('install')
        self.assertTrue((self.profile / 'Liveries/F-23B/F-23B Test/skin.dds').is_file())
        self.assertEqual(json.loads((self.state / 'receipt.json').read_text())['source_commit'], 'fixture')

    def test_modified_manual_installation_is_preserved_and_refused(self):
        with zipfile.ZipFile(self.archive) as z:
            z.extractall(self.profile)
        (self.profile / 'Mods/aircraft/F-23B/entry.lua').write_bytes(b'owner customization')
        before = self.profile_hashes()
        with self.assertRaisesRegex(ValueError, 'Move the existing'):
            self.setup_action('install')
        self.assertEqual(self.profile_hashes(), before)
        self.assertFalse(self.state.exists())

    def test_unrelated_livery_survives_install_and_remove(self):
        own = self.profile / 'Liveries/F-23B/Owner design/description.lua'
        own.parent.mkdir(parents=True)
        own.write_bytes(b'keep owner livery')
        self.setup_action('install')
        self.setup_action('remove')
        self.assertEqual(own.read_bytes(), b'keep owner livery')

    def test_fresh_install_does_not_request_administrator(self):
        with patch.object(setup, 'is_admin', return_value=False) as admin:
            setup.perform('install', self.dcs, self.profile, self.archive, request_elevation=True)
        admin.assert_not_called()

    def test_elevation_only_for_verified_legacy_cleanup_and_before_changes(self):
        self.cockpit.write_bytes(b'fixture cockpit' + setup.HOOK)
        before = self.profile_hashes()
        with patch.object(setup, 'is_admin', return_value=False):
            with self.assertRaises(setup.ElevationRequired):
                setup.perform('install', self.dcs, self.profile, self.archive, request_elevation=True)
        self.assertEqual(self.profile_hashes(), before)
        self.assertEqual(self.cockpit.read_bytes(), b'fixture cockpit' + setup.HOOK)
        self.assertFalse(self.state.exists())

    def test_upgrade_from_october_3_release(self):
        self.setup_action('install')
        path = self.state / 'receipt.json'
        record = json.loads(path.read_text())
        record['source_commit'] = setup.OCTOBER_3_RELEASE
        path.write_text(json.dumps(record))
        self.setup_action('install')
        self.assertEqual(json.loads(path.read_text())['source_commit'], 'fixture')

    def test_upgrade_from_v14_release(self):
        self.setup_action('install')
        path = self.state / 'receipt.json'
        record = json.loads(path.read_text())
        record['source_commit'] = setup.V14_RELEASE
        path.write_text(json.dumps(record))
        self.setup_action('install')
        self.assertEqual(json.loads(path.read_text())['source_commit'], 'fixture')


if __name__ == '__main__':
    unittest.main()
