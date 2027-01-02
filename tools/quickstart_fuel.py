# SPDX-License-Identifier: MIT
"""Check the reviewed Quick Start data layout without executing mission code."""
import io
import re
import zipfile

ROOT = 'F-23B/Missions/QuickStart/'
AIRCRAFT = 'F-23B/F-23B.lua'
CAUCASUS = range(12, 33)
HOME = 25  # Kutaisi, the start airfield in every ground mission


def member(name):
    """The same bytes on Windows and Linux."""
    info = zipfile.ZipInfo(name)
    info.create_system = 0
    return info


def capacity(definition):
    rows = re.findall(rb'(?m)^[ \t]*M_fuel_max[ \t]*=[ \t]*(\d+),', definition)
    if len(rows) != 1 or int(rows[0]) <= 0:
        raise ValueError('Expected one positive aircraft internal fuel capacity')
    return int(rows[0])


def player_fuel(text):
    """Match only the player unit and its own payload in the pinned export format."""
    players = list(re.finditer(rb'(?m)^( +)\["skill"\] = "Player",', text))
    if len(players) != 1:
        raise ValueError('Expected exactly one Quick Start player')
    player = players[0]
    indent = player[1]
    if len(indent) < 4:
        raise ValueError('Unexpected unit indentation')
    # A sibling or closing brace has less indentation than a unit property.
    edges = list(re.finditer(rb'(?m)^ {0,' + str(len(indent)-1).encode() + rb'}\S', text))
    start = max((m.start() for m in edges if m.start() < player.start()), default=0)
    end = next((m.start() for m in edges if m.start() > player.start()), len(text))
    unit = text[start:end]
    if not re.match(rb' *\[\d+\] = \{', unit) or unit.count(b'["type"] = "F-23B"') != 1:
        raise ValueError('Unexpected Quick Start player type or layout')
    payload = list(re.finditer(rb'(?ms)^' + indent + rb'\["payload"\] = \{\r?\n(.*?)^' + indent + rb'\},', unit))
    if len(payload) != 1:
        raise ValueError('Expected one player payload')
    body = payload[0][1]
    row = re.search(rb'(?m)^' + indent + rb'    \["fuel"\] = (\d+),[ \t]*\r?$', body)
    if not row or body.count(b'["fuel"]') != 1:
        raise ValueError('Expected one integer player fuel value')
    offset = start + payload[0].start(1) + row.start(1)
    return int(row[1]), offset, offset + len(row[1])


def airfields(home):
    """DCS places a parked player only at an airfield that the mission lists. Name all of Caucasus."""
    row = ('        [{}] = {{ ["coalition"] = "{}", ["unlimitedMunitions"] = true, ["unlimitedAircrafts"] = true, '
           '["unlimitedFuel"] = true, ["dynamicSpawn"] = false, '
           '["gasoline"] = {{ ["InitFuel"] = 100 }}, ["jet_fuel"] = {{ ["InitFuel"] = 100 }}, '
           '["diesel"] = {{ ["InitFuel"] = 100 }}, ["methanol_mixture"] = {{ ["InitFuel"] = 100 }}, '
           '["OperatingLevel_Air"] = 10, ["OperatingLevel_Eqp"] = 10, ["OperatingLevel_Fuel"] = 10, '
           '["speed"] = 16.666666, ["size"] = 100, ["periodicity"] = 30, '
           '["suppliers"] = {{}}, ["weapons"] = {{}}, ["aircrafts"] = {{}} }},\n')
    rows = ''.join(row.format(n, 'BLUE' if n == home else 'NEUTRAL') for n in CAUCASUS)
    return f'warehouses = {{\n    ["airports"] = {{\n{rows}    }},\n    ["warehouses"] = {{}},\n}}\n'.encode()


def correct_original(data, full):
    """Only called with a hash-verified original. Preserve every other member."""
    out = io.BytesIO()
    with zipfile.ZipFile(io.BytesIO(data)) as original, zipfile.ZipFile(out, 'w') as target:
        if original.namelist().count('mission') != 1:
            raise ValueError('Expected one mission member')
        for name in original.namelist():
            raw = original.read(name)
            if name == 'mission':
                value, start, end = player_fuel(raw)
                if value != 7200:
                    raise ValueError('Review the original fuel setting')
                raw = raw[:start] + str(full).encode() + raw[end:]
            elif name == 'warehouses':
                if b'["airports"] = {},' not in raw:
                    raise ValueError('Review the original airfield list')
                raw = airfields(HOME)
            target.writestr(member(name), raw)
    return out.getvalue()


def finite_fuel(text, section, path):
    """Both reviewed Lua sections are flat tables. Reject missing or ambiguous settings."""
    key = b'["' + section + b'"]'
    tables = re.findall(rb'(?m)^    ' + re.escape(key) + rb' = \{([^{}]*)\},\r?$', text)
    if (text.count(key) != 1 or len(tables) != 1 or text.count(b'unlimitedFuel') != 1
            or not re.search(rb'(?:^|,)\s*\["unlimitedFuel"\] = false\s*(?:,|$)', tables[0])):
        raise ValueError(f'{path}: expected one unlimitedFuel = false in {section.decode()}')


def start_airfield(text, archive, path):
    """A parked start needs its own airfield in the mission's list, on the player's side."""
    for number in re.findall(rb'\["airdromeId"\] = (\d+)', text):
        listed = archive.read('warehouses') if 'warehouses' in archive.namelist() else b''
        if not re.search(rb'(?m)^ +\[' + number + rb'\] = \{ \["coalition"\] = "BLUE"', listed):
            raise ValueError(f'{path}: start airfield {number.decode()} is not in the airfield list')


def validate_quickstarts(files):
    full = capacity(files[AIRCRAFT])
    found = set()
    for path, data in files.items():
        if path.startswith(ROOT) and path.endswith('.miz'):
            with zipfile.ZipFile(io.BytesIO(data)) as archive:
                if archive.namelist().count('mission') != 1:
                    raise ValueError(f'{path}: expected one mission member')
                if archive.namelist().count('options') != 1:
                    raise ValueError(f'{path}: expected one options member')
                text = archive.read('mission')
                value, _, _ = player_fuel(text)
                finite_fuel(text, b'forcedOptions', path)
                finite_fuel(archive.read('options'), b'difficulty', path)
                start_airfield(text, archive, path)
            if value != full:
                raise ValueError(f'{path}: expected full internal fuel ({full} kg), found {value} kg')
            found.add(path[len(ROOT):])
    menu = re.findall(r'(?m)^\s*file\s*=\s*"([^"]+\.miz)"', files[ROOT + 'quickstart.lua'].decode())
    if len(menu) != len(found) or set(menu) != found or not found:
        raise ValueError('Quick Start menu and mission inventory differ')
