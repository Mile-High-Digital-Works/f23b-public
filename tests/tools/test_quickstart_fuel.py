# SPDX-License-Identifier: MIT
import io
from pathlib import Path
import sys
import unittest
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
from quickstart_fuel import AIRCRAFT, HOME, ROOT, airfields, capacity, correct_original, validate_quickstarts

DEFINITION = (Path(__file__).resolve().parents[2] / 'Mods/aircraft' / AIRCRAFT).read_bytes()
UNIT = b'''    [1] = {
        ["payload"] = {
            ["fuel"] = 7200,
        },
        ["skill"] = "Player",
        ["type"] = "F-23B",
    },
'''
AI = UNIT.replace(b'Player', b'High').replace(b'[1]', b'[2]')


FORCED = b'    ["forcedOptions"] = { ["unlimitedFuel"] = false },\n'
OPTIONS = FORCED.replace(b'forcedOptions', b'difficulty')


def mission(text, forced=FORCED, options=OPTIONS, warehouses=None):
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, 'w') as z:
        z.writestr('mission', text + forced)
        if options is not None:
            z.writestr('options', options)
        if warehouses is not None:
            z.writestr('warehouses', warehouses)
    return buf.getvalue()


def inventory(data):
    return {AIRCRAFT: DEFINITION, ROOT + 'quickstart.lua': b'    file = "test.miz",\n',
            ROOT + 'test.miz': data}


class QuickStartFuel(unittest.TestCase):
    def test_fix_only_the_player(self):
        self.assertEqual(capacity(DEFINITION), 4900)
        for pre, post in ((AI, b''), (b'', AI)):
            before = mission(pre + UNIT + post)
            with self.assertRaisesRegex(ValueError, '7200 kg'):
                validate_quickstarts(inventory(before))
            after = correct_original(before, 4900)
            with zipfile.ZipFile(io.BytesIO(after)) as z:
                self.assertEqual(z.read('mission'), pre + UNIT.replace(b'7200', b'4900') + post + FORCED)
                self.assertEqual(z.read('options'), OPTIONS)
            validate_quickstarts(inventory(after))

    def test_ambiguous_or_nonplayer_input_rejected(self):
        for invalid in (UNIT + UNIT, AI, UNIT.replace(b'F-23B', b'other'),
                        UNIT.replace(b'7200,', b'7200,\n            ["fuel"] = 4900,'),
                        UNIT.replace(b'7200', b'-1'), UNIT.replace(b'fuel', b'unknown')):
            with self.assertRaises(ValueError):
                correct_original(mission(invalid), 4900)

    def test_menu_and_capacity_drift(self):
        files = inventory(mission(UNIT.replace(b'7200', b'4900')))
        for definition in (DEFINITION.replace(b'4900', b'4800'), b'', DEFINITION + b'\n' + DEFINITION):
            with self.assertRaises(ValueError):
                validate_quickstarts({**files, AIRCRAFT: definition})
        with self.assertRaises(ValueError):
            validate_quickstarts({**files, ROOT + 'quickstart.lua': b'file = "other.miz"'})

    def test_unlimited_fuel_rejected_in_either_section(self):
        full = UNIT.replace(b'7200', b'4900')
        for key, section in [('forced', FORCED), ('options', OPTIONS)]:
            for bad in (b'', section * 2, section.replace(b'false', b'true'),
                        section.replace(b'false', b'"false"'), section.replace(b'Fuel', b'Other'),
                        section.replace(b'false', b'false, ["unlimitedFuel"] = true')):
                with self.subTest(key=key, bad=bad), self.assertRaisesRegex(ValueError, 'unlimitedFuel'):
                    validate_quickstarts(inventory(mission(full, **{key: bad})))
        with self.assertRaisesRegex(ValueError, 'options member'):
            validate_quickstarts(inventory(mission(full, options=None)))

    def test_parked_start_needs_its_airfield(self):
        empty = b'warehouses = {\n    ["airports"] = {},\n    ["warehouses"] = {},\n}\n'
        parked = b'    ["airdromeId"] = 25,\n'
        full = UNIT.replace(b'7200', b'4900') + parked
        for bad in (None, empty, airfields(HOME + 1)):
            with self.assertRaisesRegex(ValueError, 'start airfield 25'):
                validate_quickstarts(inventory(mission(full, warehouses=bad)))
        validate_quickstarts(inventory(correct_original(mission(UNIT + parked, warehouses=empty), 4900)))
        with self.assertRaisesRegex(ValueError, 'original airfield list'):
            correct_original(mission(UNIT, warehouses=airfields(HOME)), 4900)

    def test_every_mission_checked(self):
        files = inventory(mission(UNIT.replace(b'7200', b'4900')))
        files[ROOT + 'quickstart.lua'] += b'    file = "other.miz",\n'
        files[ROOT + 'other.miz'] = mission(UNIT)
        with self.assertRaisesRegex(ValueError, 'other.miz'):
            validate_quickstarts(files)


class PracticeFlights(unittest.TestCase):
    def test_generated_flight_conditions(self):
        from unittest.mock import patch
        import hashlib
        import practice_flights as practice
        source = io.BytesIO()
        with zipfile.ZipFile(source, 'w') as z:
            z.writestr('mission', '''["descriptionBlueTask"] = "task",
["descriptionText"] = "text",
["start_time"] = 36000,
["atGround"] = { ["dir"] = 0, ["speed"] = 0 }''')
        data = source.getvalue()
        def generate(title):
            with patch.object(practice, 'EXPECTED', hashlib.sha256(data).hexdigest()), \
                 patch.object(practice, 'LESSONS', {title: practice.LESSONS[title]}):
                name, content = next(practice.lessons(data))
                self.assertIn(title, name)
                with zipfile.ZipFile(io.BytesIO(content)) as mission:
                    return mission.read('mission').decode()
        self.assertIn('["start_time"] = 79200', generate('Night Familiarization'))
        self.assertIn('["speed"] = 5', generate('Crosswind Landing'))
        self.assertIn('["speed"] = 0', generate('Emergency Procedures'))

    def test_navigation_route_is_offshore(self):
        import re
        import practice_flights as practice
        text = practice.navigation(
            '["x"] = -284206.9375, ["y"] = 685057.375,\n["points"] = {\n[1] = {},\n                                    },')
        north, east = practice.START
        self.assertIn(f'["x"] = {north}, ["y"] = {east}', text)
        points = [(name, float(x), float(y)) for name, x, y in
                  re.findall(r'name="(\w+)".*?x=(-?[\d.]+), y=(-?[\d.]+)', text)]
        self.assertEqual([name for name, _, _ in points], ['SOUTH', 'WEST', 'HOME'])
        self.assertEqual(points[-1][1:], practice.START)
        # The coast near this route lies at about y = 597000 to 615000 m. Keep at least 10 km clear.
        for _, x, y in points:
            self.assertTrue(-290000 < x < -240000)
            self.assertLess(y, 588000)
