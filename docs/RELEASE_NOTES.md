# F-23B Black Widow II v1.6.2

This version has had short test flights only. See [known limits](../KNOWN_ISSUES.md).

- Five new solo practice flights and five additional kneeboard cards. The aircraft shares one identical surface map across eight liveries.

## Internal air-to-ground weapons

- New internal loadouts: three GBU-38 or two GBU-32.
- The project HARM uses less drag and a longer, lower-thrust sustain burn.
- In A/G, Weapon Release stays pressed for as long as you hold it. It was cut to 1.25 seconds before, which stopped long AUTO, salvo and HARM PB releases. Two quick presses now stay separate.
- Every A/G release lowers the trapezes, with or without the weapon and radar connection.
- Weapon Release now opens the bay and lowers the trapezes in every master mode, so the HARM Pullback shortcut also works.
- The trigger in A/G opens the gun door. It opened the missile bay before.
- Mission editor tasks now include CAS, Ground Attack, Pinpoint Strike and Runway Attack.

## Electronic warfare

- The heat signature is lower: 0.25 in dry power and 0.5 in afterburner. It was 0.75 and 4.0, the same as the Hornet. This applies to player and AI aircraft.
- The mission editor no longer offers a data cartridge for the F-23B. The mod never supplied the files behind that option.
- The pilot guide has a new electronic warfare section.

## Mission Editor

- COMM 1 and COMM 2 now each have 20 preset channels that you can set per mission. The defaults match the Hornet's.
- New aircraft get a datalink callsign from their flight name, so Enfield 1-1 starts as ED 11. Every jet started as FT 11 before. Aircraft already saved in a mission keep their callsign.

## Maintenance changes since v1.6.1

- The aircraft writes to `dcs.log` only when something fails. Its verbose logging option has been removed.
- The weapon and radar helper now supports **DCS 2.9.34.31370**.
- The Block II seeker no longer locks aircraft of your own coalition before launch.
- Helper startup handles other DCS threads closing, retries briefly when a thread is busy and restores memory protection in the correct order.
- Stations 1 and 9 also accept the stock AIM-9X. Two new presets carry only stock weapons, so they do not depend on the weapon and radar connection.
- Stock radar missiles such as AIM-120C remain available when a DCS update switches the weapon and radar connection off. The F-23B friendly-target check is off in that state. A connection fault at startup on a supported build still blocks radar launches. A fault during flight blocks them only until the connection answers again; it is now retried on every update instead of staying off for the flight.
- A second trigger press during a missile launch is kept and fires after the first launch completes. It was lost before.
- Quick Starts that begin on the ground now place you in the jet. They could leave you on the F10 map before.
- All production Quick Starts request the declared full internal fuel load of 4,900 kg (about 10,800 lb). Fuel burn settings are unchanged.
- The low-speed recovery no longer pushes the nose the wrong way when the jet is inverted. Below 260 knots with the nose high, a pull now completes a loop. Recovery with the lift above the horizon is unchanged.
- Coastal Navigation and High Altitude Cruise now start over the Black Sea. The previous start was about 17 km inland.
- Parked cold jets show a centered V-tail and level flaperon droop. The leading edge can rise only 3 degrees, down from a possible 31. The canopy has standard DCS open, close and ejection steps.
- The aircraft no longer edits your saved controls file. If you come from an old version and the weapon buttons do nothing, set the six listed in the pilot guide again.
- Center stick and rudder now sends neutral pedal input to native steering and releases held rudder keys.
- A MALICE clean-up that fails when a mission ends is tried again when the next mission starts. It could leave the MALICE features off for that whole mission before.
- If a DCS update renames one of the six Hornet weapon controls that the F-23B takes over, that one control stays as the Hornet defines it and the rest of the control list still loads.
- The keyboard commands for the left and right throttle alone now count toward supersonic thrust, like the commands for both throttles.
- A MALICE launch zone that cannot be set up is now reported in `dcs.log`.
- Setup names every changed or added file in one message. It named one file per run before.

- The main wheel collision centers follow the visible strut compression path. Suspension settings are unchanged.
- A second exterior model simplifies the gear and intake interiors beyond about 0.93 miles. Close geometry is unchanged.
- An optional keyboard action recenters the stick and rudder while keeping both throttle positions. Assign it under Flight Control. No existing key is assigned automatically.
- Ground contact uses wheel loads as the struts extend. Briefly missing speedbrake readings retain the last position. Mixed pedal and keyboard recovery now releases held rudder keys.

- Verify Install compares the installed and bundled build IDs, reports added files and offers a shareable summary.
- Setup offers profile selection, a preview before changes and an optional GitHub version check.
- Two solo Caucasus Quick Starts cover circuits and navigation. The pilot guide includes both exercises.
- Manual upgrades now move old documents and supplied files aside together after backup.

## v1.6.1 baseline

Setup reports recovery paths if restoration cannot finish.

**DCS 2.9.33.31054.1.** The helper has updated file identities and native hook locations. Both missiles hit in short head-on test shots.

MALICE now preserves second-pulse eligibility when measured range is not closing. Before launch, Block II excludes competing objects while a hostile aircraft is designated. Missile motors, seekers and declared performance values are unchanged. Invalid MALICE fuel or seeker-field data is refused, accepted descriptor values restore exactly on shutdown, and energy-error messages no longer imply every prior change was undone.
Radar-missile consent is refused when native mode data cannot be read. A failed trigger release keeps retrying across target and weapon changes. Hook installation checks WorldGeneral before use, rolls back a failed pointer transaction, and matches each MALICE component to its live simulation scheme.

Custom diagnostic popups are removed. Concise failures remain in `dcs.log`. Setup lists the installed and required game versions under **Verify Install**.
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

Use the supplied `F-23B-Retribution-08999f366907-Windows.zip` for the save repair. Its matching source is `F-23B-Retribution-08999f366907-source.zip`.
Open **Campaign Setup** in Setup for instructions. Keep the original campaign and test a separately named copy.
If autosave fails, save the advanced turn with **Save As**. Do not process the results again.

The published v1.6 companion can quit after a failed or cancelled save.

Read the supplied `KNOWN_ISSUES.md` for current limitations.

THIS MATERIAL IS NOT MADE OR SUPPORTED BY EAGLE DYNAMICS SA.
