# F-23B Black Widow II v1.6

This candidate improves damage response and makes the F-23B easier to use in dynamic campaigns. The aircraft requires Windows and an installed, activated DCS F/A-18C Hornet. The weapon and radar connection targets DCS 2.9.32.30490.

## Aircraft

- Landing-gear drag follows the extension of all three legs.
- Each flap keeps its native position. Partial extension contributes to lift and drag.
- Speedbrake drag follows actual deployment, including automatic retraction.
- Weapon release stays paired across master-mode changes. Setup and the cockpit explain when the weapon connection is off.
- The revised project HARM has a gray exterior and a project-authored projectile definition. The Hornet supplies its stock cockpit data.
- Release builds keep development tuning and recorders disabled. Livery country entries, version labels and bay documentation were corrected.

## Campaigns and installation

- Bundled CAP, SEAD and DEAD presets work as defaults in supported campaign generators. Retribution mission generation was verified offline.
- The optional Retribution companion includes corrected F-23B patrol planning, a mission-role display and a BARCAP loadout warning. It also fixes mixed-flight recovery and final debrief updates and adds F-23B artwork and Air Wing livery previews.
- The in-game F-23B kneeboard includes a quick-reference card. A printable version is in the pilot guide.
- Setup adds **Verify Install**, **Copy Results** and **Campaign Setup**. Both aircraft install methods include the [campaign guide](CAMPAIGNS.md).
- Setup handles failed temporary writes and detects a running DCS dedicated server. The [PvE guide](PVE_SERVER.md) describes the manual Core-only host path.
- Both nozzles and the exterior light blackout state are registered for network animation. Live PvE joins and remote animations remain unverified.

An earlier smoke flight confirmed gear extension and flap movement. The version-specific 2.9.32 helper update passes offline checks against a stock Hornet capture. AI bay-door sequencing, AI HARM release in generated campaigns and VR remain unverified. See [known limitations](../KNOWN_ISSUES.md).

THIS MATERIAL IS NOT MADE OR SUPPORTED BY EAGLE DYNAMICS SA.
