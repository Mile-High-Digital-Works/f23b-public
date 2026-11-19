# SPDX-License-Identifier: MIT
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from mission_check import check_mission


class MissionCheckTests(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.mission = Path(directory.name) / 'campaign.miz'

    def write_mission(self, table, name='mission'):
        with ZipFile(self.mission, 'w') as archive:
            archive.writestr(name, table)

    def test_slots_and_loadout_warnings(self):
        self.write_mission(r"""
        --[=[ Commentary can contain braces { and quotation marks ". ]=]
        mission = { ["coalition"] = { blue = { country = { [1] = {
            plane = { group = {
                [1] = { name = "Black Widows BARCAP", task = "CAP", units = {
                    { type = 'F-23B', name = "Lead \"Pilot\"", skill = "Player",
                      payload = { pylons = {{ CLSID = "{F23B-AGM88G}" }} } };
                    { type = "F-23B", name = "Wingman", skill = "Client" },
                    { type = "F-23B", name = "AI Empty", skill = "High",
                      payload = { pylons = {{ CLSID = "<CLEAN>" }} } },
                    { type = "F-23B", name = "AI Missing", skill = "Average" },
                    { type = "F-23B", name = "AI Armed", skill = "High",
                      payload = { pylons = {{ CLSID = "{F23B-AIM424-MALICE}" }} } },
                    { type = "F/A-18C", name = "Other aircraft", skill = "High" },
                }},
                [2] = { name = "Black Widows SEAD", task = "SEAD", units = {
                    { type = "F-23B", name = "AI on SEAD", skill = "High",
                      payload = { pylons = {{ CLSID = "{F23B-AGM88G}" }} } },
                }},
            }},
        }}}}, briefing = [=[Ignore this text: "type" = "F-23B", { }]=] }
        """)
        before = self.mission.read_bytes()
        output = check_mission(self.mission)
        self.assertIn('Player slots (2)', output)
        self.assertIn('Lead "Pilot" (Player, BARCAP)', output)
        self.assertIn('Wingman (Client, BARCAP)', output)
        self.assertIn('Warnings (3)', output)
        self.assertIn('Empty AI loadout: blue / Black Widows BARCAP / AI Empty', output)
        self.assertIn('Empty AI loadout: blue / Black Widows BARCAP / AI Missing', output)
        self.assertIn('SEAD loadout on BARCAP: blue / Black Widows BARCAP / Lead "Pilot"', output)
        self.assertNotIn('Other aircraft', output)
        self.assertNotIn('AI on SEAD', output)
        self.assertEqual(self.mission.read_bytes(), before)

    def test_plain_cap_preserves_the_saved_role(self):
        self.write_mission("""
        mission = { coalition = { blue = { country = {{ plane = { group = {{
            name = 'Patrol', task = 'CAP', units = {{
                type = 'F-23B', skill = 'High', name = 'Widow',
                payload = { pylons = {{ CLSID = '{F23B-AGM88G}' }} }
            }}
        }}} }} }} }
        """)
        output = check_mission(self.mission)
        self.assertIn('Player slots (0)', output)
        self.assertIn('SEAD loadout on CAP: blue / Patrol / Widow', output)
        self.assertNotIn('BARCAP', output)

    def test_nonliteral_mission_is_rejected(self):
        self.write_mission('mission = { coalition = {} }; extra_code()')
        with self.assertRaisesRegex(ValueError, 'single mission table'):
            check_mission(self.mission)

    def test_missing_mission_entry_is_reported(self):
        self.write_mission('mission = { coalition = {} }', 'description')
        with self.assertRaisesRegex(ValueError, 'top-level mission entry'):
            check_mission(self.mission)

    def test_oversized_mission_is_reported(self):
        self.write_mission('mission = { coalition = {} }')
        with patch('mission_check.MAX_MISSION_BYTES', 12):
            with self.assertRaisesRegex(ValueError, 'exceeds'):
                check_mission(self.mission)
