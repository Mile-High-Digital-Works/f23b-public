# Known limitations

**v1.6.1 candidate** — The weapons and radar connection targets DCS 2.9.33.31054.1. Short head-on controls passed for both missiles. Wider combat conditions remain unverified.
The revised flight bridge, control migration, landing gear and exterior await a DCS check.

## Compatibility

- **Multiplayer is untested. VR is untested.**
- Windows and an installed, activated F/A-18C Hornet are required.
- The candidate weapon and radar connection targets **DCS 2.9.33.31054.1**.
- The connection switches off on incompatible DCS builds. Check **Verify Install** or the `F23B_RADAR` entry in `dcs.log`.
- Radar missile launches, including stock AIM-120C, are blocked while the connection is off.
- MALICE, Block II, project HARM operation, radar upgrades and SA 640 are also unavailable.
- Flight, the native cockpit and radar, bays, lights and liveries remain available.
- The installer is unsigned. Use the ZIP if Windows warns about it.

## Weapons and AI

- Hornet cockpit labels remain: AMRAAM selects MALICE; Sidewinder selects Block II; HARM selects the project AGM-88G.
- MALICE recovery after sustained tracking loss has offline checks but remains unconfirmed in DCS.
- Full missile engagement ranges are not established. Published design values do not guarantee a hit.
- MALICE loft control does not impose a hard altitude ceiling.
- Block II helmet-cued shots remain unverified. Post-launch datalink and lock-on after launch are not implemented.
- A player HARM shot passed on the earlier maintenance build. Comparative behavior and AI launch decisions remain unverified.
- HARM PB and SP modes, an 85-mile TOO hit and automatic TOO loft remain unverified.
- AI MALICE can launch with closed main bay doors. AI Block II bay sequencing and AI HARM attacks remain unverified.
- AI missile enhancements require the weapon helper on the simulation controlling the missile.
- AI and dedicated-server missiles without that helper do not receive those enhancements.
- Move MALICE from station 3 to station 2 in older missions.

## Campaign saves

The published v1.6 companion can quit after a failed or cancelled save.
Use the supplied private `F-23B-Retribution-08999f366907-Windows.zip` for the save repair. Its matching source is `F-23B-Retribution-08999f366907-source.zip`.
Keep a separate backup. Follow [Campaign Setup](docs/CAMPAIGNS.md) to check a named copy before generating another mission.
Offline save checks cannot confirm that a particular campaign will reopen.

## Flight and controls

- Performance is a fictional aircraft design, not measured YF-23 performance.
- AI top speed, supersonic idle response and the complete regional damage response remain unverified.
- The gear, flaps and speedbrake changes pass offline tests. The earlier smoke flight confirmed gear extension and flap movement.
- Ground steering authority decreases with speed. Use rudder and differential braking at higher speeds.
- Automatic migration of existing Hornet weapon bindings has offline checks; migration from older saved profiles remains unverified.

[Pilot guide](docs/PILOT_GUIDE.md) ·
[Feedback and questions](https://github.com/Mile-High-Digital-Works/f23b-public/discussions) ·
[Report a bug](https://github.com/Mile-High-Digital-Works/f23b-public/issues/new?template=bug_report.yml)
