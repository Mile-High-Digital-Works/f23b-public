# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate private adapter names and callback selection in our own loader."""
from pathlib import Path
import re
import sys

source, output = map(Path, sys.argv[1:])
loader = (source / 'native_loader.cpp').read_text()
loader = loader.replace('#include "names.hpp"', '#include "names.hpp"\nFARPROC f23b_select_callback(const char*, FARPROC);')
# Select the project callbacks straight after the loop that loads the native ones.
anchor = 'throw std::runtime_error("Native callback contract mismatch");\n    }\n'
assert loader.count(anchor) == 1
loader = loader.replace(anchor, anchor + '    for (std::size_t i = 0; i < count; ++i) callbacks[i] = f23b_select_callback(names[i], callbacks[i]);\n')
(output / 'loader.cpp').write_text(loader)
definition = output / 'exports.def'
definition.write_text(definition.read_text().replace('LIBRARY F23B_NativeForward', 'LIBRARY F23B_ForceBridge'))
