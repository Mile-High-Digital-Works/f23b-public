# SPDX-License-Identifier: MIT
"""Stage the corrected Caucasus missions and derive solo exercises offline."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import re
import zipfile

from quickstart_fuel import capacity, correct_original, member

SOURCE = 'F-23B - Caucasus - Hot Start.miz'
EXPECTED = '6ec55b03587b7efc6c4306a6405417744de8f85c1a7b6b80ac25e1c2c7d909db'
ORIGINALS = {
    "F-23B - Caucasus - Cold Start.miz": "e2d9bcfeaf169751ebf12924d16b1d205ad7f5e3b428e723ee28eff8ad9f9652",
    "F-23B - Caucasus - Free Flight.miz": "5ff6c61864c57e223307ddbd7e34cfa4763bd7ff30d03ad51582297d03183c33",
    "F-23B - Caucasus - Hot Start.miz": "1c9092525f5270ad563f08691b5fb22afb0577ba23387cecd3a7fc1a8229088e"
}
LESSONS = {
    'Circuit Practice': (
        'Hot start. Clear, calm daylight. Use the F10 map to note the runway and taxi route. '
        'Check steering and both brakes at walking pace. Fly a visual circuit back to this field. '
        'Make a low pass on the first circuit, then fly a second approach to a full stop. '
        'Go around if the sight picture or speed is changing rapidly. Check remaining fuel after parking.'),
    'Coastal Navigation': (
        'Air start over the Black Sea at about 23,000 ft. Stabilize level flight. '
        'Use the F10 map to follow the triangular route from START to SOUTH, WEST and HOME. '
        'HOME is your starting point over water. Compare fuel at each turn and hold altitude '
        'through the two right turns. End the exercise over HOME. No landing required.'),
    'Night Familiarization': 'Hot start at 22:00. Set cockpit lighting before taxi. Identify the runway on F10, then locate the taxiway edges and runway lights outside. Fly one circuit and compare the night sight picture with Circuit Practice. If you lose the runway, climb away and reorient.',
    'Instrument Approach': 'Hot start in clear daylight. Pick a runway and check its approach aids and course on the F10 map. Set up the available guidance before departure. Fly an extended circuit. Cross-check heading, altitude and descent against the runway outside. If guidance is unavailable use the heading and altitude displays for a visual approach. Go around on the first pass.',
    'Crosswind Landing': 'Hot start with a north-south surface wind of about 10 kt. Confirm the wind and runway on F10. Fly a circuit and watch for drift on final. Compare the ground track with the nose direction. Go around if you cannot keep the runway centerline in view. Repeat Circuit Practice in calm air for comparison.',
    'High Altitude Cruise': 'Air start over water at about 23000 ft. Climb to 32000 ft on the first leg. Level off, set steady power and note fuel and speed at SOUTH and WEST. Compare fuel use on the same leg in Coastal Navigation. End over HOME.',
    'Emergency Procedures': 'Hot start. No failures are injected. Rehearse an interrupted takeoff at taxi speed. Check the runway is clear, roll slowly, call STOP, reduce power and brake to a full stop. Clear the runway. Review the controller recovery card while parked. Do not disconnect devices in flight.',
}
# 40 km west of Free Flight, over the Black Sea. All three turning points are offshore.
START = (-249685.71428571, 577257.14285714)


def navigation(text):
    # X increases north, Y increases east.
    north, east = START
    text = text.replace('-284206.9375', str(north)).replace('685057.375', str(east))
    text = re.sub(r'^ +\["(?:parking|parking_id|airdromeId)"\].*\n', '', text, flags=re.M)
    text = text.replace('From Parking Area Hot', 'Turning Point').replace('TakeOffParkingHot', 'Turning Point')
    text = text.replace('["alt"] = 45,', '["alt"] = 7000,').replace('["speed"] = 0,', '["speed"] = 200,')
    text = text.replace('["heading"] = -1.8403763553639', '["heading"] = 3.14159265359')
    text = text.replace('["psi"] = 1.8403763553639', '["psi"] = -3.14159265359')
    text = text.replace('["zoom"] = 5000', '["zoom"] = 85000')
    anchor = text.index('["points"] = {')
    end = text.index('\n                                    },', anchor)
    extra = []
    for i, (label, dx, dy, eta) in enumerate([('SOUTH', -30000, 0, 150),
                                             ('WEST', -30000, -40000, 350),
                                             ('HOME', 0, 0, 600)], 2):
        extra.append(f'[{i}] = {{name="{label}", action="Turning Point", type="Turning Point", '
                     f'x={north + dx}, y={east + dy}, '
                     f'alt=7000, alt_type="BARO", speed=200, speed_locked=true, ETA={eta}, '
                     'ETA_locked=false, properties={addopt={}}, task={id="ComboTask", params={tasks={}}}},')
    return text[:end] + '\n' + '\n'.join(extra) + text[end:]


def lessons(data):
    if hashlib.sha256(data).hexdigest() != EXPECTED:
        raise ValueError('Review the changed Hot Start mission before deriving exercises')
    with zipfile.ZipFile(io.BytesIO(data)) as original:
        template = original.read('mission').decode('utf-8')
        for title, description in LESSONS.items():
            text = template.replace('F-23B Hot Start', 'F-23B ' + title)
            for key in ('descriptionBlueTask', 'descriptionText'):
                text, count = re.subn(r'(\["' + key + r'"\] = )".*?",', lambda m: m[1] + json.dumps(description) + ',', text)
                if count != 1:
                    raise ValueError(key)
            if title in ('Coastal Navigation', 'High Altitude Cruise'):
                text = navigation(text)
                if title == 'High Altitude Cruise':
                    if text.count('alt=7000,') != 3:
                        raise ValueError('Unexpected cruise waypoints')
                    text = text.replace('alt=7000,', 'alt=9754,')
            elif title == 'Night Familiarization':
                if text.count('["start_time"] = 36000') != 1:
                    raise ValueError('Unexpected mission start')
                text = text.replace('["start_time"] = 36000', '["start_time"] = 79200')
            elif title == 'Crosswind Landing':
                calm = '["atGround"] = { ["dir"] = 0, ["speed"] = 0 }'
                if text.count(calm) != 1:
                    raise ValueError('Unexpected surface wind')
                text = text.replace(calm, calm.replace('["speed"] = 0', '["speed"] = 5'))
            else:
                text = text.replace('["start_time"] = 36000', '["start_time"] = 54000')
            output = io.BytesIO()
            with zipfile.ZipFile(output, 'w') as archive:
                for name in original.namelist():
                    archive.writestr(member(name), text.encode() if name == 'mission' else original.read(name))
            yield SOURCE.replace('Hot Start', title), output.getvalue()


def stage_originals(source, destination):
    definition = Path(__file__).resolve().parents[1] / 'Mods/aircraft/F-23B/F-23B.lua'
    full = capacity(definition.read_bytes())
    outputs = {}
    for name, expected in ORIGINALS.items():
        raw = (source / name).read_bytes()
        if hashlib.sha256(raw).hexdigest() != expected:
            raise ValueError(f'Original Quick Start differs: {name}')
        outputs[name] = correct_original(raw, full)
    outputs.update(lessons(outputs[SOURCE]))
    destination.mkdir(exist_ok=False)
    for name, data in outputs.items():
        with (destination / name).open('xb') as target:
            target.write(data)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('quickstart', type=Path, help='Disposable QuickStart staging directory')
    parser.add_argument('--originals', type=Path, help='Published v1.6.1 QuickStart folder. Writes the missions to a new directory.')
    args = parser.parse_args()
    folder = args.quickstart
    if args.originals:
        stage_originals(args.originals, folder)
    else:
        for name, data in lessons((folder / SOURCE).read_bytes()):
            with (folder / name).open('xb') as target:
                target.write(data)
