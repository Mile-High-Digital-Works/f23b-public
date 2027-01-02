# Install or remove F-23B

Requires Windows and an installed, activated **DCS: F/A-18C Hornet**.
F-23B v1.6.2 targets **DCS 2.9.34.31370**.
Both options install the same aircraft, weapons, ten liveries, six F-23B kneeboard cards and documentation.
See [known limits](KNOWN_ISSUES.md) before you install.

Choose one installation method below.

| Method | Download |
| --- | --- |
| Copy and paste | [F-23B-v1.6.2.zip](https://github.com/Mile-High-Digital-Works/f23b-public/releases/download/v1.6.2/F-23B-v1.6.2.zip) |
| Installer | [F-23B-v1.6.2-Setup.exe](https://github.com/Mile-High-Digital-Works/f23b-public/releases/download/v1.6.2/F-23B-v1.6.2-Setup.exe), which does the same thing for you |

## One-time step for September 17 or 18 users

Those releases changed DCS game files. Copying the ZIP cannot undo those changes.
Before your first manual upgrade, close DCS and run **Repair** from the DCS launcher.
Select **Check all files (slow)** and let it finish, including the installed Hornet module.
Then follow **Upgrade** below. Do not restore the old mod's game-file backups afterward.

The changes were in three stock files: `aim120_family.lua`, `aim9_family.lua`, and the Hornet's `device_init.lua`.
A full repair restores those files. The old backup folder does not execute and can remain unused.
See [ED's repair instructions](https://www.digitalcombatsimulator.com/en/support/faq/709/).
Alternatively, use this release's setup to remove verified old changes automatically.

## Copy and paste

Extract the ZIP first. Its root contains `Mods`, `Liveries`, `Kneeboard` and `F-23B-docs`.
Use the Saved Games profile DCS actually uses, such as `Saved Games\DCS` or `Saved Games\DCS.openbeta`.
Do not copy the outer ZIP folder. This profile-relative layout also works with OvGME and Open Mod Manager.
Set the mod manager's target to that Saved Games profile, and disable an older package before enabling this one.

**Install**

- Close DCS.
- Drag the extracted contents into `Saved Games\DCS`.

**Before an upgrade or removal**

1. Close DCS and its updater. Confirm the profile you use. If you installed with Setup or a mod manager, use that tool to upgrade or remove it.
2. Make a dated backup outside the profile **before changing any files**. Include both aircraft folders, your `Config\Input` folder, supplied livery folders, six F-23B kneeboard cards and `F-23B-docs`. Check that you can open the backup. Keep your personal edits separate.
3. If a folder links to another location, stop and use the tool that created the link. Leave your live `Config\Input`, personal missions and unrelated liveries in place.

**Upgrade a manual installation**

- Move the following items out of the profile together. Use a separate, empty folder outside Saved Games.
  - `Mods\aircraft\F-23B` and `Mods\aircraft\F-23B-Player`
  - The ten supplied `F23B-01-...` through `F23B-10-...` folders under `Liveries\F-23B`
  - The supplied JPG files in `Kneeboard\F-23B` (compare against your previous ZIP and keep personal pages) and the entire `F-23B-docs` folder
- Copy the four top-level folders from the extracted ZIP into the profile. Copying over old files can leave obsolete documents, including an earlier livery inventory.
- Run **Verify Install** if available. Check your axes and switches before your first flight. If the upgrade fails, move the new items aside and restore the previous set together.

**Remove a manual installation**

Follow the backup and move steps above. Skip copying the new files. Keep your backup until you have checked your other aircraft and personal files.
Licences, notices and corresponding-source details are together in `F-23B-docs`.

## Installer

1. Close DCS, its updater and ModelViewer.
2. Run the **F-23B-<version>-Setup.exe** supplied with your download.
3. Confirm the DCS game folder and Saved Games profile.
4. Select **Install / Repair**. Review the profile, build and proposed changes. Cancel if anything looks wrong. **Remove** has the same confirmation step.

No separate Python installation is needed. Administrator permission is requested only to remove earlier F-23B game-file changes.
Use **Remove** in setup to remove the aircraft, supplied liveries, the quick-reference card and documentation.
Setup keeps your controls, missions, unrelated liveries and personal kneeboard pages.
If setup finds a changed supplied file, move it to a backup location before continuing.
Run **Install / Repair** again to restore the supplied file.

Use **Verify Install** to check your selected profile against the known release files and compare your DCS binaries with the helper requirements. The report distinguishes the installed and bundled builds by source commit. An intact older release can pass. Check the build IDs as well as the counts. An added file under a managed folder can prevent upgrades. Back it up and move it outside that folder. **Copy Results** omits local paths and added filenames. Review the text before sharing it.

**Check for updates** contacts GitHub only when selected. It compares the Setup version to the latest public release. It sends no profile details and downloads no update. To check manually, open [GitHub Releases](https://github.com/Mile-High-Digital-Works/f23b-public/releases/latest).

Select **Campaign Setup** for Retribution instructions. With a manual install, open [Campaign Setup](docs/CAMPAIGNS.md) in `F-23B-docs/docs`. The companion is optional.

Use the supplied `F-23B-Retribution-08999f366907-Windows.zip` for the save repair. Its matching source is `F-23B-Retribution-08999f366907-source.zip`.
See `CAMPAIGN-SETUP.md` in the companion folder for recovery steps.

## Switching methods

Setup adopts an unchanged manual install when its complete file set matches a known release.
Setup recognizes the September 29, October 1 and October 3 releases, v1.4, v1.5, v1.5.1, v1.5.2, v1.6, published v1.6.1 and the bundled build.
If files differ, setup preserves them and displays one instruction:

> Move the existing F-23B aircraft, supplied liveries, docs and quick-reference card to a backup location, then run setup again.

To switch from setup to manual installation, use setup's **Remove**, then follow **Install** above.
Setup keeps its receipt outside the DCS profile, under `%LOCALAPPDATA%\F-23B\installs`.
Development directory links are not supported by setup.

## DCS updates

Use v1.6.2 for DCS 2.9.34.31370. Both options allow installation on other DCS builds. The ZIP has no installation-time version check.
Use **Verify Install** in Setup to check compatibility. The aircraft records connection failures in `dcs.log` under `F23B_RADAR`.
While the connection is off, stock radar missiles such as AIM-120C remain available.
The F-23B friendly-target check is off, so identify targets before launch.
MALICE, Block II, project HARM operation, radar upgrades and the 640 NM SA scale are unavailable.
Flight, the native Hornet cockpit and radar, bays, lights and liveries remain available.
Check the supported DCS version before downloading [the latest release](https://github.com/Mile-High-Digital-Works/f23b-public/releases/latest).
DCS 2.9.29.27468 users can retain the [September 29 release](https://github.com/Mile-High-Digital-Works/f23b-public/releases/tag/release-2026-09-29).

## First flight and help

Start DCS and select an **F-23B Quick Start** mission. It uses the Langley livery.
Move MALICE from station 3 to station 2 in older missions.
Check your Hornet bindings under **Controls → F-23B**. Use **Kneeboard On/Off** to view the six cards.
Open the bundled [pilot guide](docs/PILOT_GUIDE.html). [Download the guide](https://github.com/Mile-High-Digital-Works/f23b-public/releases/download/v1.6.2/F-23B-v1.6.2-Pilot-Guide.html).
Choose any supplied `F-23B |` livery in the mission editor or rearming menu.

**Windows warns about the unsigned installer:** use the ZIP.

[Feedback and questions](https://github.com/Mile-High-Digital-Works/f23b-public/discussions) ·
[Report a bug](https://github.com/Mile-High-Digital-Works/f23b-public/issues/new?template=bug_report.yml)

THIS MATERIAL IS NOT MADE OR SUPPORTED BY EAGLE DYNAMICS SA.
