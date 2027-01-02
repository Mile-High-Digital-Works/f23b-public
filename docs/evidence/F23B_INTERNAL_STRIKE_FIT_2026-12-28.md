# Internal strike stores: fit and settings

December 28, 2026. Offline work only. Nothing here was run in DCS.
The GBU-12, LITENING and internal AGM-88C loadouts were later removed from v1.6.2. Their rows stay as a record of the fit check.

## Fit check

The check used the October 13 bay build (`door-malice-bay.blend`, SHA-256 starts `7b39a0e7`) and the project missile meshes.
Later exterior builds were not measured. The bay interior is assumed unchanged.
Stock stores were represented by cylinders, not by their models. Lengths and widths come from each model's bounding box.
Each body uses its real diameter. Each tail uses the full fin span, swept through a circle.

| Store | Half length | Body radius | Tail radius |
| --- | --- | --- | --- |
| GBU-38 | 1.239 m | 0.137 m | 0.181 m |
| GBU-32 | 1.605 m | 0.178 m | 0.249 m |
| GBU-12, fins folded | 1.639 m | 0.137 m | 0.230 m |

The folded GBU-12 fin radius is an estimate. Its bounding box covers the open fins, which do not fit.

Each layout was tested against the bay, the fuselage, both doors at eleven positions, the door missiles and the neighbouring stores.
The path down through the open bay was tested every 0.05 m, straight down, with the doors fully open.

| Layout | Smallest clearance found |
| --- | --- |
| GBU-38 on 2, 3 and 7, with MALICE or AIM-120C on both doors | At least 10 mm, between bombs |
| GBU-32 on 3 and 7, door mounts and station 2 empty | At least 15 mm |
| GBU-12 on 3 and 7, door mounts and station 2 empty | At least 30 mm |
| LITENING on 5, inside the fuselage | At least 100 mm |

GBU-32 and GBU-12 touch the door missiles, so the loadout rules exclude that combination.

## Stores that do not fit

The bay is about 148 in long.

| Store | Length |
| --- | --- |
| AGM-84E SLAM | 179 in |
| AGM-84H SLAM-ER | 176 in |
| AGM-88C, normal shape | 167 in |
| AGM-154 JSOW | 162 in |
| GBU-31 | 160 in |
| AGM-84D Harpoon | 154 in |

GBU-31(V)3/B (150 in) and GBU-16 (148 in) are as long as the bay itself, so they leave no clearance.

## HARM settings

| Setting | Before | Now |
| --- | --- | --- |
| `Cx0` and `CxB` factor | 1.0 | 0.35 |
| Sustain fuel | 57 kg | 71.25 kg |
| Sustain duration | 15 s | 60 s |
| `t_marsh` | 12 s | 60 s |

Launch mass, boost, impulse, lift, seeker, warhead and guidance are unchanged. These are fictional game values.
They match the October 14 trial on DCS 2.9.30: a hit from 85.01 miles in 116.9 seconds, with 1,122 knots just before impact.
The trial aimed for Mach 2 at impact and reached about Mach 1.7. All recorded TOO shots descended from release; none lofted.

The removed internal AGM-88C declared the stock weapon type `{4, 4, 8, 65}` and the project shape. Its simulation, range and cockpit data were stock.

## Limits

Release behavior, SMS pages, alignment, jettison and AI use need a DCS check.
