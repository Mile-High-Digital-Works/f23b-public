# SPDX-License-Identifier: MIT
"""Read the literal mission table from a DCS .miz without executing Lua."""
import re
from zipfile import ZipFile


MAX_MISSION_BYTES = 32 * 1024 * 1024
HARM_STORES = {'{F23B-AGM88G}', '{AGM_88C}'}
PLAYER_SKILLS = {'Player', 'Client'}
TOKEN = re.compile(
    r'(?P<skip>\s+|--\[(?P<comment_eq>=*)\[.*?\](?P=comment_eq)\]|--[^\r\n]*)'
    r'|(?P<quoted>"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\')'
    r'|(?P<long>\[(?P<string_eq>=*)\[.*?\](?P=string_eq)\])'
    r'|(?P<number>-?(?:0[xX][0-9a-fA-F]+|(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?))'
    r'|(?P<word>[a-zA-Z_][a-zA-Z_0-9]*)|(?P<symbol>[{}\[\]=,;])|(?P<invalid>.)',
    re.DOTALL,
)
ESCAPE = re.compile(r'\\(\r\n|[0-9]{1,3}|x[0-9a-fA-F]{2}|z\s*|.)', re.DOTALL)
ESCAPES = dict(a='\a', b='\b', f='\f', n='\n', r='\r', t='\t', v='\v', z='', **{'\r\n': '\n'})
LITERALS = {'nil': None, 'true': True, 'false': False}


def quoted_string(text):
    def escaped(match):
        value = match[1]
        if value.isdecimal():
            return chr(int(value))
        if value.startswith('x'):
            return chr(int(value[1:], 16))
        return '' if value.startswith('z') else ESCAPES.get(value, value)

    return ESCAPE.sub(escaped, text[1:-1])


class MissionTable:
    """Parse the data-only subset of Lua used by saved DCS missions."""

    def __init__(self, text):
        self.tokens = (token for token in TOKEN.finditer(text) if token.lastgroup != 'skip')
        self.current = next(self.tokens, None)

    def pop(self):
        token = self.current
        if token is None:
            raise ValueError('Unexpected end of the mission table.')
        self.current = next(self.tokens, None)
        return token

    def take(self, value):
        if self.current is not None and self.current[0] == value:
            self.pop()
            return True
        return False

    def expect(self, value):
        if not self.take(value):
            raise ValueError(f'Expected {value!r} in the mission table.')

    def read(self):
        self.expect('mission')
        self.expect('=')
        self.expect('{')
        mission = self.table(1)
        self.take(';')
        if self.current is not None:
            raise ValueError('Expected a single mission table.')
        return mission

    def value(self, depth):
        token = self.pop()
        kind, text = token.lastgroup, token[0]
        if text == '{':
            return self.table(depth + 1)
        if kind == 'quoted':
            return quoted_string(text)
        if kind == 'long':
            trim = len(token['string_eq']) + 2
            value = text[trim:-trim]
            return value.removeprefix('\r\n') if value.startswith('\r\n') else value.removeprefix('\n')
        if kind == 'number':
            number = text.lower().lstrip('-')
            if number.startswith('0x'):
                return int(text, 16)
            return float(text) if '.' in number or 'e' in number else int(text)
        if text in LITERALS:
            return LITERALS[text]
        raise ValueError('Unsupported value in the mission table.')

    def table(self, depth):
        if depth > 128:
            raise ValueError('The mission table is nested too deeply.')
        table, index = {}, 1
        while not self.take('}'):
            if self.take('['):
                key = self.value(depth)
                if not isinstance(key, (str, int, float)):
                    raise ValueError('Unsupported key in the mission table.')
                self.expect(']')
                self.expect('=')
            elif self.current and self.current.lastgroup == 'word' and self.current[0] not in LITERALS:
                key = self.pop()[0]
                self.expect('=')
            else:
                key, index = index, index + 1
            table[key] = self.value(depth)
            if not (self.take(',') or self.take(';')):
                self.expect('}')
                break
        return table


def table(value, key):
    child = value.get(key) if isinstance(value, dict) else None
    return child if isinstance(child, dict) else {}


def label(value, fallback):
    return (' '.join(value.split()) or fallback) if isinstance(value, str) else fallback


def f23b_aircraft(mission):
    for side, coalition in table(mission, 'coalition').items():
        for country in table(coalition, 'country').values():
            for group in table(table(country, 'plane'), 'group').values():
                if not isinstance(group, dict):
                    continue
                group_name = label(group.get('name'), 'Unnamed group')
                role = label(group.get('task'), 'Unknown task').upper()
                # DCS stores both BARCAP and TARCAP as CAP. Preserve explicit BARCAP names.
                if role == 'CAP' and re.search(r'\bBARCAP\b', group_name, re.IGNORECASE):
                    role = 'BARCAP'
                for unit in table(group, 'units').values():
                    if isinstance(unit, dict) and unit.get('type') == 'F-23B':
                        unit_name = label(unit.get('name'), 'Unnamed aircraft')
                        yield f'{side} / {group_name} / {unit_name}', role, unit


def check_mission(path):
    with ZipFile(path) as archive:
        entries = [entry for entry in archive.infolist() if entry.filename == 'mission']
        if len(entries) != 1:
            raise ValueError('The .miz must contain one top-level mission entry.')
        entry = entries[0]
        if entry.file_size > MAX_MISSION_BYTES:
            raise ValueError('The mission table exceeds 32 MiB.')
        with archive.open(entry) as source:
            data = source.read(MAX_MISSION_BYTES + 1)
        if len(data) > MAX_MISSION_BYTES:
            raise ValueError('The mission table exceeds 32 MiB.')
    mission = MissionTable(data.decode('utf-8-sig', errors='replace')).read()
    if not isinstance(mission.get('coalition'), dict):
        raise ValueError('The mission table has no coalition data.')

    slots, warnings, total = [], [], 0
    for name, role, unit in f23b_aircraft(mission):
        total += 1
        skill = label(unit.get('skill'), 'AI')
        stores = {
            pylon['CLSID'] for pylon in table(table(unit, 'payload'), 'pylons').values()
            if isinstance(pylon, dict) and isinstance(pylon.get('CLSID'), str)
            and pylon['CLSID'] not in ('', '<CLEAN>')
        }
        if skill in PLAYER_SKILLS:
            slots.append(f'{name} ({skill}, {role})')
        elif not stores:
            warnings.append(f'Empty AI loadout: {name} ({role})')
        if role in ('BARCAP', 'CAP') and HARM_STORES & stores:
            warnings.append(f'SEAD loadout on {role}: {name}')

    return '\n'.join([
        'F-23B mission check',
        f'Mission: {path.name}',
        f'F-23B aircraft: {total}',
        '',
        f'Player slots ({len(slots)})',
        *(slots or ['None']),
        '',
        f'Warnings ({len(warnings)})',
        *(warnings or ['None']),
    ])
