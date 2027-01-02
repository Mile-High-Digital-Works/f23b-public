# Build and test

The aircraft runtime targets Windows x64. Install Visual Studio 2022 with its
C++ build tools, CMake 3.25+, Python 3.11+, and DCS with the activated F/A-18C
Hornet. Use the headers in your own DCS installation; they are not bundled here.

## Flight bridge

From the repository root, replacing the DCS path with your installation:

```powershell
cmake -S native/force-bridge -B build/bridge -A x64 -DDCS_ROOT="C:/Program Files/Eagle Dynamics/DCS World" -DF23B_INDEPENDENT_CORE=ON -DFIT_PARAMETERS_DIR="$PWD/native/flight-core"
cmake --build build/bridge --config Release
ctest --test-dir build/bridge -C Release --output-on-failure
```

The library is `build/bridge/Release/F23B_ForceBridge.dll`. It uses the installed
Hornet's native system callbacks. Building this DLL does not create the complete
aircraft download: licensed visual assets are separate inputs.

## Tests without DCS

The flight-model tests use a project-authored interface stub when DCS headers are
unavailable. The stub tests calculations and integration code, not the real SDK
ABI or flight inside DCS.

Install NumPy for calibration replay and Pillow for graphics checks. Use the same Python interpreter for pip and CMake.

```powershell
python -m pip install -r requirements-release.txt
cmake -S native/flight-core -B build/core -DFIT_PARAMETERS_DIR="$PWD/native/flight-core"
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
python -B -m unittest discover -s tests/tools -v
python -B tools/verify_source.py
python -B tests/check_branding.py
lua tests/lua/radar_upgrade_spec.lua
lua tests/lua/exterior_visual_adapter_spec.lua
lua tests/lua/input_bridge_profile_spec.lua
lua tests/lua/engine_visual_registration_spec.lua
lua tests/lua/malice_blockii_hornet_spec.lua
```

The installer tests use temporary fixtures. They do not patch an installed game.
Use Lua 5.1 for the Lua specs. DCS uses that version.

Hosted CI runs the Python checks and the flight-core tests on Windows and Linux.
On Linux, it also runs the five Lua specs with Lua 5.1. It runs the three
radar-helper tests that need no Windows headers, and the steering, ground-yaw
and propulsion bridge tests.
On Windows, it also builds `F23B_Radar.dll` with MinGW `g++` and runs the
radar-helper test groups. It builds and runs the same three bridge tests with MSVC.
Hosted CI does not build `F23B_ForceBridge.dll`. That build, the bridge
control-output and bridge-model tests, and each check in DCS need the DCS
headers of a local Windows installation.

## Native radar helper

`F23B_Radar.dll` connects the project weapons, radar support and SA scale in
memory while an F-23B is flown. It checks the exact DCS binaries in
`config/releases/dcs-requirements.json` before it changes anything, and it
restores the original bytes when the session closes. It needs MinGW-w64 `g++`:

```powershell
./native/radar-helper/build.ps1
```

The script runs the native test groups and writes the DLL to `build/native-radar`.

## Release packaging

`tools/package_release.py` packages the aircraft module files of the released
build. `config/releases/release-v1.6.2.json` pins every runtime file by
SHA-256 and lists the unused files that the release removes, with reasons.
Every shipped script and configuration file must equal the committed source.
For v1.5, `config/releases/menu-v1.5.json` selects the revised slate. Packaging
reads those exact PNG bytes from the supplied runtime and checks hashes and
dimensions; it does not regenerate the artwork. Font files are not bundled.
The release pin sets `runtime_is_final` to true for byte preservation.
Packaging preserves
every module byte, including Quick Start missions, and checks installed parity.

```powershell
python -m pip install -r requirements-release.txt
python -B tools/package_release.py --runtime-dir "PATH/TO/RELEASE/Mods/aircraft" --liveries-dir "PATH/TO/PACK/Liveries/F-23B"
```

Check the actual menu PNGs with `python -B tests/check_branding.py --runtime-dir "PATH/TO/RELEASE/Mods/aircraft"`.
Hosted CI checks the committed menu manifest; licensed runtime images remain local release inputs.

Select the committed release pin with `--pin config/releases/release-<version>.json`.
The release module folders are a separate release input and are not downloaded by CI.
They contain the licensed visual derivatives. The Blender sources for these
derivatives are not part of the corresponding software source.
Before release, compare both rebuilt DLLs with the released runtime by code
section hash. Other sections contain build paths and timestamps, so whole-file
hashes can differ. The v1.5 helper and bridge match their corresponding source rebuilds by normalized content.
Packaging produces local release files. It does not publish them or change repository visibility.

## Windows setup executable

After committing the source and packaging the aircraft as above:

```powershell
python -m venv .venv
.venv/Scripts/python.exe -m pip install -r requirements-setup.txt
.venv/Scripts/python.exe tools/build_setup.py --aircraft-zip "PATH/TO/F-23B-v1.6.2.zip"
```

The build uses [PyInstaller](https://pyinstaller.org/en/stable/usage.html) to bundle
Python, Tk, setup and the exact aircraft ZIP into one setup EXE.
Only builders install these dependencies. The EXE and its checksum are placed
beside the aircraft/source archives. The payload must match the committed source.
The GUI requests administrator access only when verified earlier game-file changes need restoration. Command-line fixture runs can operate without
elevation in temporary folders. Setup never downloads code at runtime.
The executable is unsigned unless a release maintainer signs it separately.
Before release, match LICENCE.md Annexes D to G to the bundled component versions.

Setup installs only into the Saved Games profile. It adds nothing to the DCS
game folder. It removes the September 18 cockpit connection and restores the
September 17 missile files when they are present.

For a complete release, add `--companion-dir PATH` to the Setup build command.
Use the directory containing both companion archives named in the campaign guide.
Check all six SHA-256 entries before publication. A standalone Setup build lists only four assets.
Existing output folders and installers are protected. Retain earlier releases unchanged.
The release pin selects a versioned livery inventory. Its model and all paint and description hashes must agree with the pin.

## ZIP/setup parity

Extract the ZIP into a clean profile fixture. Install the compiled EXE into a second
clean fixture with an empty Config directory. Compare both with this command:

```powershell
python tools/verify_installation.py --aircraft-zip "PATH/F-23B-v1.6.2.zip" --profile "PATH/TO/FIXTURE"
```

The check compares every file path and SHA-256, including documentation and liveries.
Setup receipts remain outside the profile so both methods install identical files.
Repeat against the actual compiled EXE for fresh install, repair, removal, historical
upgrades, matching manual adoption, modified manual refusal, and a mismatched DCS fixture.
Packaging preserves the released aircraft bytes. A documentation-only package needs no new flight test.

## v1.6.2

The helper targets DCS 2.9.34.31370. Its eight file hashes and native sites were checked against installed binaries and a stock-Hornet capture.
Native unit checks and twenty captured-ranking scenarios pass. Scripted flights on DCS 2.9.34 covered MALICE, Block II, AGM-88G, GBU-38, GBU-32, one takeoff and one loop. Most were flown once.
They did not cover a normal landing or full handling. Multiplayer and VR remain unverified.
The flight defaults retain the existing handling and dry-power curve.
The [HARM definition record](docs/evidence/F23B_AGM88G_DEFINITION_2026-11-16.md) separates retained settings from pending flight validation.
Production uses fixed flight settings. Build with the default CMake options in a fresh directory.
The package builder checks the committed inventory, bridge identity and ten Quick Start missions.
No flight recording or tuning folder is needed.

The retired flight model and its tests are absent from the build and source archive.
The source archive, DLL code sections and module manifest identify the same implementation.

The offline tests use NumPy for recorded-data checks.

```powershell
python -m pip install -r requirements-release.txt
cmake -S native/flight-core -B build/core -DFIT_PARAMETERS_DIR="$PWD/native/flight-core"
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
```


## Practice flights and read-only verification

Start with a fresh staging copy of the published v1.6.1 runtime. Apply the pinned candidate
runtime inputs including the committed Quick Start list, keyboard profile, LOD table and rebuilt bridge.
Stage both the revised collision shell and the separate distant model from the licensed runtime inventory.
The original near model remains byte-identical. To stage the ten full-fuel missions, use
`python -B tools/practice_flights.py "NEW_FOLDER" --originals "PUBLISHED_RUNTIME/Mods/aircraft/F-23B/Missions/QuickStart"`.
The input must be the original published v1.6.1 missions. The destination must be new.
Copy the resulting ten MIZ files into the staging QuickStart folder alongside the committed
quickstart.lua. The packager checks the menu and the F-23B player fuel value in every mission.

For the shared surface material, use the original maps listed under
`shared_texture.original_maps` in the v1.6.1 livery inventory. Verify all eight
against the listed SHA-256 and stage one unchanged copy at the recorded
`runtime_path` under Mods/aircraft. Omit the eight redundant maps from the
staged liveries. Use the ten committed description.lua files. The two remaining
per-livery material maps and all color textures keep their original hashes.
The installer owns six named cards individually and leaves personal pages alone.

For a disposable test profile, run the compiled Setup with
`--action verify --dcs-root GAME --profile PROFILE --result NEW_JSON_FILE`.
Choose a new result path outside the game and profile. Exit 0 means an intact recognized
installation with matching dependencies. Compare installed_commit with bundled_commit separately.
Exit 1 indicates failed verification. Invalid arguments or output paths can return 2.
