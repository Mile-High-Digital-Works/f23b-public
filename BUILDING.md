# Build and test

The aircraft runtime targets Windows x64. Install Visual Studio 2022 with its
C++ build tools, CMake 3.25+, Python 3.11+, and DCS with the activated F/A-18C
Hornet. Use the headers in your own DCS installation; they are not bundled here.

## Flight bridge

From the repository root, replacing the DCS path with your installation:

```powershell
cmake -S native/force-bridge -B build/native-v15 -A x64 -DDCS_ROOT="D:/Eagle Dynamics/DCS World" -DF23B_INDEPENDENT_CORE=ON -DFIT_PARAMETERS_DIR="$PWD/native/flight-core"
cmake --build build/native-v15 --config Release
ctest --test-dir build/native-v15 -C Release --output-on-failure
```

The library is `build/native-v15/Release/F23B_ForceBridge.dll`. It uses the installed
Hornet's native system callbacks. Building this DLL does not create the complete
aircraft download: licensed visual assets are separate inputs.

## Tests without DCS

The flight-model tests use a project-authored interface stub when DCS headers are
unavailable. The stub tests calculations and integration code, not the real SDK
ABI or flight inside DCS.

Install NumPy for calibration replay and Pillow for graphics checks. Use the same Python interpreter for pip and CMake.

```powershell
python -m pip install -r requirements-release.txt
cmake -S native/flight-core -B build/core-v15 -DFIT_PARAMETERS_DIR="$PWD/native/flight-core"
cmake --build build/core-v15 --config Release
ctest --test-dir build/core-v15 -C Release --output-on-failure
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
build. `config/releases/release-v1.6.1.json` pins every runtime file by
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
.venv/Scripts/python.exe tools/build_setup.py --aircraft-zip "PATH/TO/F-23B-v1.6.1.zip"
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

## ZIP/setup parity

Extract the ZIP into a clean profile fixture. Install the compiled EXE into a second
clean fixture with an empty Config directory. Compare both with this command:

```powershell
python tools/verify_installation.py --aircraft-zip "PATH/F-23B-v1.6.1.zip" --profile "PATH/TO/FIXTURE"
```

The check compares every file path and SHA-256, including documentation and liveries.
Setup receipts remain outside the profile so both methods install identical files.
Repeat against the actual compiled EXE for fresh install, repair, removal, historical
upgrades, matching manual adoption, modified manual refusal, and a mismatched DCS fixture.
Packaging preserves the released aircraft bytes. A documentation-only package needs no new flight test.

## v1.6.1 candidate

The helper targets DCS 2.9.33.31054.1. Its eight file hashes and native sites were checked against installed binaries and a stock-Hornet capture.
Native unit checks and twenty captured-ranking scenarios pass. An earlier candidate passed short airborne checks. The revised flight bridge and control migration have offline checks only.
These checks did not cover takeoff, landing or full handling. Multiplayer and VR remain unverified.
The flight defaults retain the existing handling and dry-power curve.
The [HARM definition record](docs/evidence/F23B_AGM88G_DEFINITION_2026-11-16.md) separates retained settings from pending flight validation.
`F23B_DEVELOPMENT_HOOKS` defaults to OFF. Release builds do not read tuning files
or use the FIT, STATE, MECHANICS, GROUND or TRACE recorder variables.
The damage logger remains disabled by default.

For development, configure a separate build directory with
`-DF23B_DEVELOPMENT_HOOKS=ON`. This enables `Config/F23B-tuning.json` and
`Logs/F23B-tuning.log` in `%USERPROFILE%\Saved Games\DCS`, or the profile named
by `F23B_SAVED_GAMES`. It also enables `F23B_FORCE_BRIDGE_FIT`,
`F23B_FORCE_BRIDGE_STATE`, `F23B_FORCE_BRIDGE_MECHANICS`,
`F23B_FORCE_BRIDGE_GROUND` and `F23B_FORCE_BRIDGE_TRACE`.
Use a separate build directory with hooks OFF for release packaging.

The retired flight model and its tests are absent from the build and source archive.
The source archive, DLL code sections and module manifest identify the same implementation.

The offline tests use NumPy for recorded-data checks.

```powershell
python -m pip install -r requirements-release.txt
cmake -S native/flight-core -B build/core-v15 -DFIT_PARAMETERS_DIR="$PWD/native/flight-core"
cmake --build build/core-v15 --config Release
ctest --test-dir build/core-v15 -C Release --output-on-failure
```

For private weapon captures, set `F23B_PRIVATE_TRACE=1` in the test process environment before DCS starts. Only that exact string enables verbose Lua weapon logs. The default has no routine traces or custom diagnostic popups; failures remain in `dcs.log`. This switch does not change weapon commands or flight settings.
