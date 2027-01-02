# SPDX-License-Identifier: MIT
"""End-to-end command-line replay regression checks."""
import csv
import math
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

EXE = sys.argv.pop(1)
HEADER = ('time,rho,sound,mass,thrust,pilot_pitch,pilot_roll,pedal,brake,gear,flap,'
          'world_vx,world_vy,world_vz,wx,wy,wz,pitch,bank,heading,p,r,q,altitude,ix,iy,iz')


def sample(t, knots=200, mass=19000):
    pitch = math.radians(35)
    speed = 200 / 1.94384449
    return [t, 1.225*(knots/200)**2, 340, mass, 0, 0, 0, 0, 0, 0, 0,
            speed*math.cos(pitch), speed*math.sin(pitch), 0, 0, 0, 0,
            pitch, 0, 0, 0, 0, 0, 3000, 31087, 240989, 168771]


class Replay(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.source = Path(tmp.name)/'input.csv'
        self.target = Path(tmp.name)/'output.csv'
        self.target.write_bytes(b'previous')

    def invoke(self, rows, status):
        with self.source.open('w', newline='') as f:
            f.write(HEADER+'\n')
            csv.writer(f).writerows(rows)
        previous = self.source.read_bytes()
        result = subprocess.run([EXE, self.source, self.target], capture_output=True, text=True)
        self.assertEqual(result.returncode, status, result.stderr)
        self.assertEqual(self.source.read_bytes(), previous)
        self.assertFalse(list(self.source.parent.glob('.replay-*')))
        return result.stderr

    def test_recovery_entry_hold_release(self):
        self.invoke([sample(0), sample(.001, 280), sample(.002, 310)], 0)
        with self.target.open() as f:
            commands = [float(r['n_cmd']) for r in csv.DictReader(f)]
        self.assertAlmostEqual(commands[0], -1)
        self.assertAlmostEqual(commands[1], -1)
        self.assertAlmostEqual(commands[2], 1, places=4)

    def test_bad_inputs_preserve_previous_result(self):
        for rows, status in (([sample(0)], 2), ([sample(0), [1]], 2),
                             ([sample(0), sample(0)], 3), ([sample(0), sample(.001, mass=0)], 4)):
            error = self.invoke(rows, status)
            self.assertEqual(self.target.read_bytes(), b'previous')
            if status == 4:
                self.assertIn('data row 2', error)
                self.assertIn('valid=0', error)

    def test_same_file_and_hard_link(self):
        self.target = self.source
        self.invoke([sample(0), sample(.01)], 2)
        self.target = self.source.with_name('alias.csv')
        self.target.hardlink_to(self.source)
        self.invoke([sample(0), sample(.01)], 2)


if __name__ == '__main__':
    unittest.main()
