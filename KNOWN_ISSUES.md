# Known limits

F-23B v1.6.2 is for **DCS 2.9.34.31370**. Weapons, takeoff and a loop were tested in DCS with short scripted flights, mostly once each. A normal landing has not been tested on this version.

## Compatibility

- Windows and an installed, activated F/A-18C Hornet are required.
- **Multiplayer and VR are untested.**
- On other DCS versions the weapon and radar connection switches off. MALICE, Block II, the AGM-88G, radar upgrades and the 640 NM SA scale then stop working, and the friendly-target check is off. Stock weapons, flight, the cockpit and the native radar keep working.
- The installer is unsigned. Use the ZIP if Windows warns about it.

## Weapons

- The cockpit shows Hornet names: AMRAAM is MALICE, Sidewinder is Block II and HARM is the AGM-88G.
- Maximum missile ranges are not established. MALICE recovery after a long tracking loss is unconfirmed.
- Block II has no datalink or lock-on after launch. Helmet-cued shots are untested.
- HARM PB and SP modes are untested. TOO does not loft automatically.
- AIM-120C and the normal AIM-9X have not been fired from the F-23B on this version.
- Weapon Release opens the bay even when there is nothing to release.
- There are no laser-guided bombs or targeting pod, because nothing is carried outside the jet. AGM-88C, GBU-16, GBU-31, cruise missiles and glide weapons do not fit the bay.
- In older missions, move MALICE from station 3 to station 2, and replace any AGM-88C with the AGM-88G.

## AI aircraft

- AI MALICE can launch through closed bay doors. Other AI weapon releases are untested.
- MALICE and Block II improvements work only when the simulation controlling the missile has the weapon connection. Dedicated servers and AI may not have it.
- AI jets do not move the main bay doors, speedbrake or nozzles, and both tail fins move the same way with rudder.

## Flight and controls

- Performance is a fictional design, not measured YF-23 data.
- Holding forward stick while inverted and nearly vertical at idle can end in a tailslide.
- A controller that stops responding can leave its last input active. Assign **Center stick and rudder** in Controls as a backup.
- The canopy may not separate visibly on ejection.

## Campaigns

- The published v1.6 Retribution companion can quit after a failed or cancelled save. Use the companion supplied with this release and follow [Campaign Setup](docs/CAMPAIGNS.md).

[Pilot guide](docs/PILOT_GUIDE.md) ·
[Feedback and questions](https://github.com/Mile-High-Digital-Works/f23b-public/discussions) ·
[Report a bug](https://github.com/Mile-High-Digital-Works/f23b-public/issues/new?template=bug_report.yml)
