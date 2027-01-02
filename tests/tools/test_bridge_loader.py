# SPDX-License-Identifier: MIT
"""The generated bridge loader must select the project flight callbacks."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[2] / 'native/force-bridge'


class BridgeLoaderTest(unittest.TestCase):
    def test_project_callbacks_follow_native_loading(self):
        with tempfile.TemporaryDirectory() as folder:
            output = Path(folder)
            (output / 'exports.def').write_text('LIBRARY F23B_NativeForward\n')
            subprocess.run([sys.executable, SOURCE / 'generate.py', SOURCE, output], check=True)
            loader = (output / 'loader.cpp').read_text()
            self.assertIn('LIBRARY F23B_ForceBridge', (output / 'exports.def').read_text())
        select = 'callbacks[i] = f23b_select_callback(names[i], callbacks[i]);'
        self.assertEqual(loader.count(select), 1)
        initialize = loader[loader.index('void initialize()'):loader.index('f23b_resolve(unsigned')]
        self.assertLess(initialize.index('GetProcAddress(native, names[i])'), initialize.index(select))


if __name__ == '__main__':
    unittest.main()
