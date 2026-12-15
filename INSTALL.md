# Install or remove F-23B

Requires Windows and an installed, activated **DCS: F/A-18C Hornet**.
The v1.6.1 candidate targets **DCS 2.9.33.31054.1**.
The updated flight bridge and control migration have offline checks only. Takeoff and landing remain unverified.
Both options install the same aircraft, weapons, ten liveries, the F-23B kneeboard card and documentation.
**Multiplayer is untested. VR is untested.**

For this candidate, use the supplied ZIP or Setup. The links below are for the published v1.6 release.

| Method | Download |
| --- | --- |
| Copy and paste | [F-23B-v1.6.zip](https://github.com/Mile-High-Digital-Works/f23b-public/releases/download/v1.6/F-23B-v1.6.zip) |
| Installer | [F-23B-v1.6-Setup.exe](https://github.com/Mile-High-Digital-Works/f23b-public/releases/download/v1.6/F-23B-v1.6-Setup.exe), which does the same thing for you |

## One-time step for September 17 or 18 users

Those releases changed DCS game files. Copying the ZIP cannot undo those changes.
Before your first manual upgrade, close DCS and run **Repair** from the DCS launcher.
Select **Check all files (slow)** and let it finish, including the installed Hornet module.
Then follow **Upgrade** below. Do not restore the old mod's game-file backups afterward.

The changes were in three stock files: `aim120_family.lua`, `aim9_family.lua`, and the Hornet's `device_init.lua`.
A full repair restores those files. The old backup folder does not execute and can remain unused.
This conclusion follows the old installer code and [ED's repair documentation](https://www.digitalcombatsimulator.com/en/support/faq/709/).
A separate cleanup is unnecessary for these three stock-file changes.
Alternatively, use this release's setup to remove verified old changes automatically.

## Copy and paste

Extract the ZIP first. Its root contains `Mods`, `Liveries`, `Kneeboard` and `F-23B-docs`.
Use the Saved Games profile DCS actually uses, such as `Saved Games\DCS` or `Saved Games\DCS.openbeta`.
Do not copy the outer ZIP folder. This profile-relative layout also works with OvGME and Open Mod Manager.
Set the mod manager's target to that Saved Games profile, and disable an older package before enabling this one.

**Install**

- Close DCS.
- Drag the extracted contents into `Saved Games\DCS`.

**Upgrade**

- Close DCS and delete `Mods\aircraft\F-23B` and `Mods\aircraft\F-23B-Player` first.
- Copy the extracted contents into the same profile, including `Kneeboard`.

**Remove**

- Close DCS and delete those two aircraft folders.
- Delete the supplied `F23B-01-...` through `F23B-10-...` folders in `Liveries\F-23B`.
- Delete `Kneeboard\F-23B\F-23B-Quick-Reference.jpg` to remove the supplied card. Keep your other kneeboard pages.
- Delete `F-23B-docs` if you no longer need it.

Keep any personal files before deleting an aircraft folder. Other aircraft and unrelated liveries can stay.
Licences, notices and corresponding-source details are together in `F-23B-docs`.

## Installer

1. Close DCS, its updater and ModelViewer.
2. Run the **F-23B-<version>-Setup.exe** supplied with your download.
3. Confirm the DCS game folder and Saved Games profile.
4. Select **Install / Repair**.

No separate Python installation is needed. Administrator permission is requested only to remove earlier F-23B game-file changes.
Use **Remove** in setup to remove the aircraft, supplied liveries, the quick-reference card and documentation.
Setup keeps your controls, missions, unrelated liveries and personal kneeboard pages.
If setup finds a changed supplied file, move it to a backup location before continuing.
Run **Install / Repair** again to restore the supplied file.

Use **Verify Install** to check your selected profile against the known release files and compare your DCS binaries with the helper requirements. Select **Copy Results** to share the read-only report.

Select **Campaign Setup** for Retribution instructions. With a manual install, open [Campaign Setup](docs/CAMPAIGNS.md) in `F-23B-docs/docs`. The companion is optional.

Use the supplied private `F-23B-Retribution-08999f366907-Windows.zip` for the save repair. Its matching source is `F-23B-Retribution-08999f366907-source.zip`.
See `CAMPAIGN-SETUP.md` in the companion folder for recovery steps.
The [published v1.6 companion](https://github.com/Mile-High-Digital-Works/f23b-public/releases/download/v1.6/F-23B-v1.6-Retribution-Windows.zip) remains available with [its original source](https://github.com/Mile-High-Digital-Works/f23b-public/releases/download/v1.6/F-23B-v1.6-Retribution-source.zip).
The published v1.6 companion can quit after a failed or cancelled save. Keep a separate backup.

## Switching methods

Setup adopts an unchanged manual install when its complete file set matches a known release.
Setup recognizes the September 29, October 1 and October 3 releases, v1.4, v1.5, v1.5.1, v1.5.2, v1.6 and the current package.
If files differ, setup preserves them and displays one instruction:

> Move the existing F-23B aircraft, supplied liveries, docs and quick-reference card to a backup location, then run setup again.

To switch from setup to manual installation, use setup's **Remove**, then follow **Install** above.
Setup keeps its receipt outside the DCS profile, under `%LOCALAPPDATA%\F-23B\installs`.
Development directory links are not supported by setup.

## DCS updates

The public v1.6 download targets DCS 2.9.32.30490. Use the supplied v1.6.1 candidate for DCS 2.9.33.31054.1. Both methods allow installation on other DCS builds. The ZIP has no installation-time version check.
Use **Verify Install** in Setup to check compatibility. The aircraft records connection failures in `dcs.log` under `F23B_RADAR`.
Radar missile launches, including stock AIM-120C, are blocked while the connection is off.
MALICE, Block II, project HARM operation, radar upgrades and the 640 NM SA scale are also unavailable.
Flight, the native Hornet cockpit and radar, bays, lights and liveries remain available.
Check the supported DCS version before downloading [the latest release](https://github.com/Mile-High-Digital-Works/f23b-public/releases/latest).
DCS 2.9.29.27468 users can retain the [September 29 release](https://github.com/Mile-High-Digital-Works/f23b-public/releases/tag/release-2026-09-29).

## First flight and help

Start DCS and select an **F-23B Quick Start** mission. It uses the Langley livery.
Move MALICE from station 3 to station 2 in older missions.
Check your Hornet bindings under **Controls → F-23B**. Use **Kneeboard On/Off** to view the card.
Open the bundled [pilot guide](docs/PILOT_GUIDE.html) for this candidate. [Published v1.6 guide](https://github.com/Mile-High-Digital-Works/f23b-public/releases/download/v1.6/F-23B-v1.6-Pilot-Guide.html).
Choose any supplied `F-23B |` livery in the mission editor or rearming menu.

**Windows warns about the unsigned installer:** use the ZIP.

[Feedback and questions](https://github.com/Mile-High-Digital-Works/f23b-public/discussions) ·
[Report a bug](https://github.com/Mile-High-Digital-Works/f23b-public/issues/new?template=bug_report.yml)

THIS MATERIAL IS NOT MADE OR SUPPORTED BY EAGLE DYNAMICS SA.
