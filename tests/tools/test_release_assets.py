# SPDX-License-Identifier: MIT
import io
import hashlib
import json
from pathlib import Path
import re
import sys
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from package_release import PIN, livery_inventory
import build_setup
from release_assets import (fix_mission, MISSION_TEXT_OLD, MISSION_TEXT_NEW,
                            MISSION_MODULES_OLD, MISSION_MODULES_NEW, MISSION_LIVERY, branding)


class ContentTests(unittest.TestCase):
    def test_release_metadata_matches_the_selected_pin(self):
        pin = json.loads((ROOT / PIN).read_bytes())
        version = pin['name'].removeprefix('F-23B-')
        for name in ('CREDITS.md', 'LICENCE.md'):
            self.assertIn(version, (ROOT / name).read_text(encoding='utf8').splitlines()[2])
        encyclopedia = ROOT / 'Mods/aircraft/F-23B/Encyclopedia/Plane/F-23B.txt'
        self.assertIn('DCS World ' + pin['dcs_version'], encyclopedia.read_text(encoding='utf8'))
        guide = (ROOT / 'docs/PILOT_GUIDE.md').read_text(encoding='utf8')
        self.assertEqual(guide.count('**Compatibility check**'), 1)

    def test_livery_record_tracks_the_model_and_all_files(self):
        pin = json.loads((ROOT / PIN).read_bytes())
        name = pin['livery_inventory']
        source = {name: (ROOT / name).read_bytes()}
        source.update({n.relative_to(ROOT).as_posix(): n.read_bytes()
                       for n in (ROOT / 'Liveries/F-23B').glob('*/description.lua')})
        self.assertEqual(livery_inventory(pin, source), name)
        record = json.loads(source[name])
        self.assertEqual(len(record['shared_texture']['original_maps']), 8)
        record['shared_texture']['sha256'] = '0' * 64
        with self.assertRaisesRegex(ValueError, 'Shared material'):
            livery_inventory(pin, {**source, name: json.dumps(record)})
        for fault in ('model', 'contact', 'distant', 'duplicate', 'missing'):
            record = json.loads(source[name])
            if fault in ('contact', 'distant'):
                record[fault + '_model_sha256'] = '0' * 64
            elif fault == 'model':
                record['model_sha256'] = '0' * 64
            elif fault == 'duplicate':
                record['schemes'].append(record['schemes'][0])
            else:
                record['schemes'][0]['files'].popitem()
            with self.assertRaises(ValueError):
                livery_inventory(pin, {name: json.dumps(record)})

    def test_setup_checksums_protect_complete_release(self):
        with tempfile.TemporaryDirectory() as folder:
            output = Path(folder)
            archive = output / 'fixture.zip'
            inputs = [archive, output / 'fixture-source.zip', output / 'fixture-Pilot-Guide.html']
            for path in inputs:
                path.write_bytes(path.name.encode())
            sums = output / 'SHA256SUMS.txt'
            sums.write_text(build_setup.checksum_text(inputs))
            self.assertEqual(build_setup.release_inputs(archive, None), inputs)
            companion = output / 'delivery'
            companion.mkdir()
            with self.assertRaises(SystemExit):
                build_setup.release_inputs(archive, companion)
            guide = (ROOT / 'docs/CAMPAIGNS.md').read_text(encoding='utf-8')
            for name in set(re.findall(r'F-23B-Retribution-[0-9a-f]+-(?:Windows|source)\.zip', guide)):
                (companion / name).write_bytes(name.encode())
            exe = output / 'fixture-Setup.exe'
            exe.write_bytes(b'fixture')
            final = build_setup.checksum_text(build_setup.release_inputs(archive, companion) + [exe])
            self.assertEqual(len(final.splitlines()), 6)
            sums.write_text(final)
            with self.assertRaises(SystemExit):
                build_setup.release_inputs(archive, None)
            self.assertEqual(sums.read_text(), final)

    def selected_art_fixture(self, folder):
        runtime = Path(folder) / 'runtime'
        name = 'F-23B/Theme/icon.png'
        data = b'\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR\x00\x00\x00\x01\x00\x00\x00\x01'
        image = runtime / name
        image.parent.mkdir(parents=True)
        image.write_bytes(data)
        manifest = Path(folder) / 'menu.json'
        manifest.write_text(json.dumps({'files': [{'path': name, 'size': [1, 1],
                            'sha256': hashlib.sha256(data).hexdigest()}]}))
        return runtime, manifest, image, name, data

    def test_selected_art_is_preserved_and_changed_pixels_are_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            runtime, manifest, image, name, data = self.selected_art_fixture(folder)
            self.assertEqual(branding(runtime, manifest), {name: data})
            image.write_bytes(data + b'changed')
            with self.assertRaisesRegex(ValueError, 'hash mismatch'):
                branding(runtime, manifest)

    def test_selected_art_dimensions_must_match_the_manifest(self):
        with tempfile.TemporaryDirectory() as folder:
            runtime, manifest, _, _, _ = self.selected_art_fixture(folder)
            value = json.loads(manifest.read_text())
            value['files'][0]['size'] = [2, 1]
            manifest.write_text(json.dumps(value))
            with self.assertRaisesRegex(ValueError, 'dimensions mismatch'):
                branding(runtime, manifest)

    def test_selected_art_cannot_escape_the_runtime(self):
        with tempfile.TemporaryDirectory() as folder:
            runtime, manifest, _, _, _ = self.selected_art_fixture(folder)
            value = json.loads(manifest.read_text())
            value['files'][0]['path'] = '../outside.png'
            manifest.write_text(json.dumps(value))
            with self.assertRaisesRegex(ValueError, 'asset path'):
                branding(runtime, manifest)

    def test_mission_requirements_match_plugins_and_other_content_is_preserved(self):
        original = ('mission = {descriptionText="' + MISSION_TEXT_OLD + '",'
                    'descriptionBlueTask="' + MISSION_TEXT_OLD + '",'
                    + MISSION_MODULES_OLD + ','
                    '["type"] = "F-23B",payload="{F23B-AIM424-MALICE}",triggers={1,2,3}}').encode()
        members = {'mission': original, 'options': b'options = {}',
                   'l10n/DEFAULT/mapResource': b'mapResource = {}'}
        source = io.BytesIO()
        with zipfile.ZipFile(source, 'w') as z:
            for n, data in members.items():
                z.writestr(n, data)
        with zipfile.ZipFile(io.BytesIO(fix_mission(source.getvalue()))) as z:
            self.assertEqual(set(z.namelist()), set(members))
            corrected = z.read('mission')
            plugin_ids = set()
            for module in ('F-23B', 'F-23B-Player'):
                entry = (ROOT / 'Mods/aircraft' / module / 'entry.lua').read_text()
                plugin_ids.add(re.search(r'local self_ID = "([^"]+)"', entry).group(1))
            requirements = re.search(rb'\["requiredModules"\]\s*=\s*\{([^}]+)\}', corrected).group(1)
            self.assertEqual(set(re.findall(r'=\s*"([^"]+)"', requirements.decode())), plugin_ids)
            restored = corrected.replace(MISSION_TEXT_NEW.encode(), MISSION_TEXT_OLD.encode())
            restored = restored.replace(MISSION_MODULES_NEW.encode(), MISSION_MODULES_OLD.encode())
            self.assertIn(MISSION_LIVERY.encode(), corrected)
            restored = restored.replace(MISSION_LIVERY.encode(), b'')
            self.assertEqual(restored, original)
            for n in members.keys() - {'mission'}:
                self.assertEqual(z.read(n), members[n])

    def test_changed_mission_format_is_not_silently_rewritten(self):
        source = io.BytesIO()
        with zipfile.ZipFile(source, 'w') as z:
            z.writestr('mission', 'mission = {descriptionText="different revision"}')
        with self.assertRaises(ValueError):
            fix_mission(source.getvalue())

    def test_unexpected_module_requirements_are_rejected(self):
        source = io.BytesIO()
        with zipfile.ZipFile(source, 'w') as z:
            z.writestr('mission', 'mission = {descriptionText="' + MISSION_TEXT_OLD
                       + '",descriptionBlueTask="' + MISSION_TEXT_OLD
                       + '",["requiredModules"] = { ["different"] = "different" }}')
        with self.assertRaisesRegex(ValueError, 'module requirements'):
            fix_mission(source.getvalue())

    def test_mixed_builds_are_rejected(self):
        from package_release import validate_edition
        pin = json.loads((ROOT / PIN).read_bytes())
        files = {n: b'' for n in pin['runtime_files']}
        sources = {n.relative_to(ROOT).as_posix() for root in ('native','tools','tests')
                   for n in (ROOT / root).rglob('*') if n.is_file()}
        bridge = 'F-23B-Player/bin/F23B_ForceBridge.dll'
        marker = b'yaw_corrected_rad' + 'F23B-flight-'.encode('utf-16le')
        internal = pin['edition'] == 'engineering'
        files[bridge] = marker if internal else b'normal'
        helper = 'F-23B-Player/bin/F23B_Radar.dll'
        detail = b'luaopen_f23b_energy_diag'
        files[helper] = detail if internal else b'normal'
        with self.assertRaisesRegex(ValueError, 'Helper edition'):
            validate_edition(pin, {**files, helper: b'normal' if internal else detail}, sources)
        validate_edition(pin, files, sources)
        with self.assertRaisesRegex(ValueError, 'Bridge edition'):
            validate_edition(pin, {**files, bridge: b'normal' if internal else marker}, sources)
        with self.assertRaisesRegex(ValueError, 'Source edition'):
            validate_edition(pin, files, sources ^ {'tools/flight_tests.py'})
        with self.assertRaisesRegex(ValueError, 'Mission edition'):
            validate_edition(pin, {**files, 'extra.miz': b''}, sources)

    def test_every_shipped_model_reference_is_pinned(self):
        pin = json.loads((ROOT / PIN).read_text())
        shipped = {n for n in pin['runtime_files'] if n not in pin['removed']}
        text = (ROOT / 'Mods/aircraft/F-23B/Shapes/F-23B.lods').read_text()
        models = re.findall(r'"([^"]+\.edm)"', text)
        self.assertEqual(models, ['F-23B-visual.edm', 'F-23B-distant.edm', 'F-23B-contact.edm'])
        distances = [float(v) for v in re.findall(r'\.edm",\s*([0-9.]+)', text)]
        self.assertEqual(distances, [1500.0, 50000.0])
        for name in models:
            self.assertIn('F-23B/Shapes/' + name, shipped)

    def test_removed_files_are_unused_by_shipped_scripts(self):
        pin = json.loads((ROOT / PIN).read_text())
        scripts = [p.read_text(encoding='utf-8', errors='replace')
                   for p in (ROOT / 'Mods/aircraft').rglob('*') if p.is_file()]
        for name in pin['removed']:
            if name.endswith('.lua'):
                self.assertFalse(any(Path(name).parent.name + '/' + Path(name).name in s for s in scripts), name)
            if name.endswith('.png'):
                self.assertFalse(any(Path(name).stem in s for s in scripts), name)


if __name__ == '__main__':
    unittest.main()
