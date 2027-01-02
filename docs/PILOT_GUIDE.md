# F-23B v1.6.2 — pilot guide

Requires an installed, activated **DCS: F/A-18C Hornet**.
**Compatibility check** · This release is for DCS 2.9.34.31370. After a DCS update, use **Verify Install** in F-23B Setup.
See [known limits](../KNOWN_ISSUES.md) before your first flight.

[Open the printable guide](PILOT_GUIDE.html). Use **Print kneeboard card** to print only the quick reference.

## Kneeboard card

**Black Widow II v1.6.2** · Both the ZIP and Setup include the flight card.
Check your bindings under **Controls → F-23B**. Use **Kneeboard On/Off** to open the kneeboard.
Go to **F-23B Kneeboard**. [Open the printable version](PILOT_GUIDE.html#kneeboard).

| Phase | What to check |
| --- | --- |
| Taxi | Use small steering inputs. Nosewheel steering authority decreases with speed. |
| Takeoff roll | Use the rudder as speed increases. |
| Fuel | Fuel use rises with thrust. Allow for much higher consumption in afterburner. |
| Approach | Check for even flap and gear extension. Unequal main gear extension can cause yaw. |
| Speedbrake | With the speedbrake out, the split panels still respond to roll inputs. |
| Rollout | Use rudder and differential braking at higher speeds. Use gentle steering inputs as you slow. |

Wing damage reduces lift and roll control. Fin damage reduces yaw control.

![The Hornet cockpit used by the F-23B](images/f23b-cockpit.jpg)

## Controls and bays

The F-23B uses the installed Hornet defaults. It does not automatically import your personal Hornet profile. Back up your controls before making changes. In Controls, choose F-23B and check the device column before loading any saved profile. Check pitch, roll, rudder, both throttles, brakes, steering, trim and the kneeboard key.

Coming from an old F-23B version? If your weapon buttons do nothing, set these six again under Controls, F-23B: second trigger detent, Weapon Release, and the Sparrow, Gun, AMRAAM and Sidewinder positions of the weapon select switch. Your saved controls file is not changed by the mod.
A brief button press queues the bay opening, weapon release and bay closing.
In A/G, holding Weapon Release keeps the bay open and the button pressed until you let go. Hold it for AUTO bombing, salvos and a HARM PB loft.
A second trigger press during a missile launch is kept and fires the next missile when the first has left.
With the weapon and radar connection on, a radar missile fires only at a hostile radar target. A no-lock launch, or a shot at a friendly or neutral aircraft, is refused.

| Weapon | Cockpit selection | Release control |
| --- | --- | --- |
| AIM-424 MALICE | A/A, AMRAAM | Trigger |
| AIM-9X Block II | A/A, Sidewinder | Trigger |
| AGM-88G AARGM-ER | A/G, HARM | Weapon Release |
| GBU-38, GBU-32 JDAM | A/G, J-82 or J-83 | Weapon Release |
| Gun | A/G or A/A, GUN | Trigger |

The gun door also uses the bay sequence. Keep the supplied F-23B control mappings.

## MALICE

1. Set MASTER ARM to ARM.
2. Select A/A and AMRAAM.
3. Designate a valid radar or supported network target.
4. Press the trigger.
5. Keep the radar operating through impact.

MALICE uses loft guidance and a second motor pulse.
It rejects chaff and retains updates for a previously supported target after its radar track disappears.
Radar OFF, standby, inhibit or loss of the radar connection ends retained support.
Range depends on launch altitude, speed, target motion and support.
Treat launch-zone cues as estimates.
Take low-altitude turning shots closer in: continued support cannot restore spent motor energy.

## Block II

1. Set MASTER ARM to ARM.
2. Select A/A and Sidewinder.
3. Enable IR cooling.
4. Obtain a seeker lock.
5. Press the trigger.

Before launch, a hostile-aircraft designation restricts the seeker to that aircraft.
Undesignate to let the seeker select another target.
The seeker does not lock aircraft of your own coalition. It can still lock neutral aircraft.
Before launch, Block II also excludes other air-to-air missiles. Flare rejection applies before launch and in flight.
Obtain the lock before you fire. Block II has no datalink or lock-on after launch.

## HARM TOO

1. Load project AGM-88G on station 2, 3 or 7, or select the SEAD preset.
2. Set MASTER ARM to ARM.
3. Select A/G, STORES, HARM and TOO.
4. Assign the HARM DDI with sensor-control left or right.
5. Select the emitter.
6. Press Cage/Uncage for H-OFF.
7. Press Weapon Release.

Each HARM needs its own Cage/Uncage handoff.
The bay adds about 0.6 seconds before release.
Keep the emitter within the TOO field of view during that delay.
TOO does not loft automatically. Use PB for a loft.

## HARM PB loft

PB is the Hornet mode that lofts the missile toward a known site. These steps follow the Hornet manual.

1. Put a waypoint on the target site.
2. Set MASTER ARM to ARM. Select A/G, STORES and HARM.
3. Select PB on the HARM format, then press UFC.
4. Choose TGT on the UFC, enter the three-digit emitter code and press ENT.
5. Select HRM pull-up. The missile then does the climbing.
6. Designate the waypoint.
7. Hold Weapon Release and follow the HUD cues until the missile launches.

## Internal strike loadouts

Every strike store is carried inside the jet and uses the normal Hornet pages. The bombs are standard DCS weapons, so they do not use the weapon and radar connection.

| Preset | Bay | Doors | Rails |
| --- | --- | --- | --- |
| Strike | 3 GBU-38 | 2 MALICE | 2 Block II |
| Stock Strike | 3 GBU-38 | 2 AIM-120C | 2 AIM-9X |
| Stock Heavy Strike | 2 GBU-32 | Empty | 2 AIM-9X |

GBU-32 needs the center trapeze and both door mounts empty.
No Hornet cruise missile or glide weapon fits the 148-inch bay.

## SEAD preset

The SEAD preset carries three HARMs, two MALICE and two Block II missiles.
MALICE uses stations 4 and 6 on the doors; station 2 accepts a third MALICE.
Move MALICE from station 3 to station 2 in older missions.

## Electronic warfare

The F-23B uses the Hornet's internal warning receiver, jammer and countermeasure dispenser. They do not use the weapon and radar connection. The jet has a very small radar signature, so the main rule is to avoid announcing yourself. These steps follow the Hornet manual.

| Situation | Jammer (ECM knob) |
| --- | --- |
| Before the fight | STBY. Allow about five minutes to warm up. |
| Enemy radars active | REC. It warns of radar locks without transmitting. |
| Locked at long range | XMIT. It jams when it detects a lock. |
| Medium and close range | Back to REC. Jamming is less effective here. |

- XMIT makes the jet's direction easier to find, and some missiles can home on the jammer.
- With the radar silent, the SA page can still show AWACS and datalink tracks. Do not rely on radar silence while a MALICE is in flight.
- The dispenser holds 60 chaff and 60 flares. The standard AUTO programs release chaff only, so release flares yourself against heat-seeking missiles.
- The heat signature is lower than a Hornet's. Afterburner doubles it, so come out of afterburner when a heat-seeker threatens.
- The jammer is internal, so no pod is needed. The mission editor offers no data cartridge for this aircraft.

## First two practice flights

These exercises are self-guided.

**Before you roll** Select the F-23B controls in DCS. Check one axis at a time for direction, full travel and duplicate assignments. Confirm both throttles return to idle and the brakes release. If a device drops out, pause and reconnect it. Check all axes. The optional keyboard action F-23B - Center stick and rudder (keep throttle) has no default key. It centers the flight controls, requests neutral steering and stops keyboard throttle movement. It keeps both throttle positions. A fresh axis input takes over. Test the binding in practice first.

**Circuit Practice** Choose Caucasus - Circuit Practice. You start on the ramp with engines running. Find the runway and taxi route on the F10 map. At walking pace check steering and both brakes. Line up, advance power smoothly and keep the centerline in sight. Once climbing steadily, raise the gear and check the indication.

**Approach and landing** Keep the field in sight. Fly a low pass to learn the sight picture. On the next circuit, slow down early, lower the gear and check the landing configuration. Use small power changes and hold a steady aim point. If you cannot stabilize, go around. After touchdown, ease the nose down and brake progressively. Steering authority fades with speed.

**Coastal Navigation** Start airborne at about 23,000 feet. Use the F10 map to trace START, SOUTH, WEST and HOME. Fly the first leg south, then turn right for WEST and right again for HOME. Hold altitude through each turn. HOME is the starting point over water. End the exercise there.

**Fuel and debrief** Quick Starts request full internal fuel (about 10,800 lb). Record fuel at the start, at each turn and on return. Compare two runs at the same altitude and speed. Note any time spent in afterburner. Check that unlimited fuel is off before comparing. For a useful report, include the build ID from Verify Install, your start type and where the result differed from what you expected.

## More practice

Use the new kneeboard cards for startup, departure, approach, controller recovery and navigation. Night Familiarization starts at 22:00. Instrument Approach is a visual-weather rehearsal with pilot-selected guidance. Crosswind Landing adds about 10 knots of surface wind. High Altitude Cruise uses the coastal route with a climb to 32,000 ft. Emergency Procedures is a slow ground exercise with no injected failures.

## Flying

**Exterior lights.** In NAV, the throttle’s Exterior Lights Switch is the master for position lights, formation strips and strobes. The left console has POSITION and FORMATION dimmers and a STROBE switch with BRT, OFF and DIM settings. The F-23B hides these three groups in A/A and A/G without changing the switch settings. The separate LDG/TAXI LIGHT switch on the left vertical panel controls one nose-gear lamp.

Fuel use rises with applied thrust. Afterburner consumes fuel much faster than dry power.
The endurance setting makes 10,800 lb of internal fuel last as if the jet carried 18,000 lb.
Unlimited-fuel missions retain unlimited fuel.

Wing damage reduces lift and roll control. Fin damage reduces yaw control.
Use small steering inputs on the ground. Steering authority decreases with speed.
Use rudder and differential braking at higher speeds.

Open the SA page and press SCL to select **640 NM**, about 737 miles.
Choose an **F-23B |** livery in the mission editor or rearming menu.

## Weapon and radar connection

Startup failures appear under `F23B_RADAR` in `dcs.log`. The briefing stays quiet. Verify Install checks the supported game files.
MALICE, Block II, the AGM-88G, radar upgrades and SA 640 are unavailable while the connection is off.
Stock radar missiles such as AIM-120C remain available. The F-23B friendly-target check is off, so identify targets before launch.
If the connection is interrupted in flight, radar launches are refused until it answers again. It is retried continuously.
Choose a **Stock** preset after a DCS update. Its AIM-9X, AIM-120C and GPS bombs use native Hornet support and need no connection. No HARM is available while the connection is off.
Flight, the native cockpit and radar, bays, lights and liveries remain available.

[Installation](../INSTALL.md) · [Known limits](../KNOWN_ISSUES.md) ·
[Feedback](https://github.com/Mile-High-Digital-Works/f23b-public/discussions)
