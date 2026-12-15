# F-23B Black Widow II v1.6.1 candidate

Control migration now validates a temporary file before replacing saved bindings. Setup reports recovery paths if restoration cannot finish.

**DCS 2.9.33.31054.1 candidate.** The helper has updated file identities and native hook locations. Short head-on controls passed for both missiles. MALICE withheld and activated its second pulse as appropriate. Block II hit fighters with and without observed flare exposure. These controls do not qualify the wider combat envelope.

MALICE now preserves second-pulse eligibility when measured range is not closing. Before launch, Block II excludes competing objects while a hostile aircraft is designated. Missile motors, seekers and declared performance values are unchanged. Invalid MALICE fuel or seeker-field data is refused, accepted descriptor values restore exactly on shutdown, and energy-error messages no longer imply every prior change was undone.
Radar-missile consent is refused when native mode data cannot be read. A failed trigger release keeps retrying across target and weapon changes. Hook installation checks WorldGeneral before use, rolls back a failed pointer transaction, and matches each MALICE component to its live simulation scheme.

Custom diagnostic popups are removed. Routine weapon traces are off by default; concise failures remain in `dcs.log`. Setup lists the installed and required game versions under **Verify Install**.
The aircraft requires Windows and an installed, activated DCS F/A-18C Hornet.

## Handling and exterior

- Intake shading follows the bend behind each lip.
- The nozzle finish follows each of the 18 petals. The liner, seals and rim reflect light differently.
- A brighter center fades to orange across the high-power face. The short plume and separate engine controls remain unchanged.

- Thrust changes smoothly as the throttles cross the afterburner detent.
- Small corrections and roll stops move the control surfaces. Split speedbrakes preserve roll corrections.
- The outboard flaperons droop on approach. Each outer panel turns on a single hinge and clears the wing through its travel.
- Each V-tail fin turns about a single hinge.
- Unequal flap positions affect the corresponding wing. Unequal main gear extension produces yaw in flight.
- Nosewheel steering, tire rotation, gear linkages and the nose-gear hose follow the gear position.

## Guides and campaigns

The v1.6.1 kneeboard covers controls, ground handling, fuel and approach. The full guide explains the exterior light switches.
Check `F23B_RADAR` in `dcs.log` for startup failures. Use Verify Install to check the exact supported game files.
Setup recognizes complete, unchanged manual v1.5.1 and v1.6 installations.

Use the supplied private `F-23B-Retribution-08999f366907-Windows.zip` for the save repair. Its matching source is `F-23B-Retribution-08999f366907-source.zip`.
Open **Campaign Setup** in Setup for instructions. Keep the original campaign and test a separately named copy.
If autosave fails, save the advanced turn with **Save As**. Do not process the results again.

The published v1.6 companion can quit after a failed or cancelled save.
The [published Windows archive](https://github.com/Mile-High-Digital-Works/f23b-public/releases/download/v1.6/F-23B-v1.6-Retribution-Windows.zip) and [source](https://github.com/Mile-High-Digital-Works/f23b-public/releases/download/v1.6/F-23B-v1.6-Retribution-source.zip) are the original v1.6 pair.

The earlier flight bridge passed short airborne checks. The revised bridge handles invalid pitch readings and awaits a DCS check. Cockpit feel, touchdown rebound, multiplayer and VR remain unverified.
Read the supplied `KNOWN_ISSUES.md` for this candidate. See [published v1.6 limitations](https://github.com/Mile-High-Digital-Works/f23b-public/blob/v1.6/KNOWN_ISSUES.md).

THIS MATERIAL IS NOT MADE OR SUPPORTED BY EAGLE DYNAMICS SA.
