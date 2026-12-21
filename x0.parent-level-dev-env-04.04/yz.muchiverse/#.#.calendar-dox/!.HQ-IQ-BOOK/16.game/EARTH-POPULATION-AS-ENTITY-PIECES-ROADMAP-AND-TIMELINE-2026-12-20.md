# Earth population as entity pieces: roadmap and timeline (2026-12-20)

> Labels: **OWNER** = said by the owner, **READ** = read in a file, **OBS** = observed in a run, **PROPOSAL** = my plan, **OPEN** = unknown. Claude Sonnet 5.5. Supersedes the "child page" idea in `WORLD-FROM-CITY-SLICES-AND-DUST-SCALE-2026-11-21.md` for this goal.

## 1. The design in the owner's words (OWNER, 2026-12-20)
- No child page. Entities can load in depending on how we want. Real cities (Charleston, the Bay) load as **entity pieces on the Earth**.
- Depending on **zoom and render**, the engine **smartly does not render what is not showing**.
- First prove **single buildings** and **walking entities**; **then** make the stuff **fit round**.
- Two scale profiles: **realistic** (alpha, planet feels big) and **big** (beta, planet feels small). Alpha and beta are the same planet; beta is the control. Proof is an mp4 flying a jet or ship around to see them.

## 2. What exists (READ / OBS; nothing below is seen working on the round Earth yet)
- **Real city data** on disk in `#.NNEST_ASSETS/`: `rta-battery` (Charleston, 168 x 254 cells at 10 m, 16 MB, `battery.pdl`, `battery-with-buildings.pdl`), `rta-bay` (San Francisco, 163 x 216 at 20 m, 24 MB), plus smaller `rta-chicago`, `rta-giza`, `rta-jerusalem`, `rta-nyc`. Sources listed in `@.apps/rta/sources.pdl`. (READ)
- **Earth page** (`@.apps/earth-moth`, page earth): real ETOPO5 positions of land, sea and snow; height compressed to a few levels (READ `earth_moth_op.c`). The page maps all longitudes and latitudes across the disc: `lon = dx/R*180`, `lat = dy/R*90`, R = 92 (READ). One cell is about 2 degrees, roughly 218 km (derived).
- **Globe draws no buildings and no entities** except the walker body (OBS: `planet alpha` and `beta` have no `geom3d.txt`, 4 `block` rows). Buildings are flat shapes placed in world space: they do not stand on the sphere's surface direction away from the pole (READ `globe_design_read` doc).
- **Engine already keeps only the nearest shapes**: a page may hold 4096, the GPU sees the nearest 2048 per frame and reports `gpu_geo_loaded`, `gpu_geo_dropped`, `gpu_geo_culled` (READ `bv_render_3d.c`, `bv_gpu_raymarch.h`; OBS `gpu_geo=102 dropped=0 culled=0`). That is the seed of "do not render what is not showing"; zoom tiers and horizon culling are **not** built (OPEN).
- **Tools left from this work**: `pdl_model_split_op`, `page_from_model_op`, `geom_xform_op`, `geom_op`, `rmmc_biome_op`, page key `space_sky=1`, `oc_job_new_op` (machines debil, mac, jb). Skill `reusable-tools-and-swarm`.

## 3. The plan (PROPOSAL), each step leaves a tool and a harness case behind
| # | Milestone | Proof (a picture or a number that can fail) | Tool left behind | Builder |
|---|---|---|---|---|
| M0 | Place table + `latlon_cell_op` (lat/lon <-> cell, from `bodies.pdl`, checked against `earth_moth_op`'s own cell->lat/lon) | 12 real places, none in the ocean by ETOPO; round trip exact | `latlon_cell_op`, `places.pdl` | free workers (mac, jb) |
| M1 | One building at a real lat/lon, painted into the globe cell (cheap proxy) | photo: the cell shows at Caserta; wrong-lat control lands elsewhere | `place_piece_op` rows `PIECE | id | model | lat | lon | rot | scale` | worker + me |
| M2 | **Oriented building** standing on the surface direction (engine) | close-zoom photo, long axis points away from the centre, stays on the surface while orbiting; `gpu_geo_dropped=0` | per-shape orientation in `BvGpuGeo`, `bvg_place_normal` | me (engine/shader) |
| M3 | **Walking entities** on the globe, many (particles) | photo of 5 people glued to the cap; walker count in `scene_report` | `entity_surface_op` | worker + me |
| M4 | **Scale profiles** realistic vs big, test page + **jet/ship flight mp4** | side-by-side diff photo; mp4 played and described | `scale_profile` rows, capture recipe | workers + me |
| M5 | **Streaming and render tiers**: load pieces within a radius of the camera, drop pieces behind the horizon or too small to see, show counts | report numbers: `loaded`, `culled_horizon`, `culled_small`; flying around keeps the frame budget | `piece_stream_op` (region loader), tier rows in data | me (engine) + worker data |
| M6 | **Charleston and the Bay as piece sets**: convert `battery.pdl` / bay data into PIECE rows at true lat/lon with a compress factor (a city is about 1/90 of one Earth cell at true scale, so it needs a scale profile) | the Battery visible at the right place; piece count and compress factor printed | `city_to_pieces_op` | workers (jb, debil) + me |
| M7 | **Fit round**: city ground painted into globe cells, buildings oriented, no gaps at the seams | photo of Charleston curving with the planet | ground layer + seam check | me |
| M8 | More bodies and places: Moon, Mars, Venus (flytrap phonk) with the Death Star, Caserta, Giza, Jerusalem | one still each | `bodies.pdl` rows, place tables | workers |

**Timeline (order, not dates; every step blocks on its proof):** M0 and M1 first (hours, workers); M2 and M3 next (the engine core, one focused block); M4 gives the first presentation; M5 before any big city; M6 and M7 only after M2 to M5 pass; M8 after M7. Free-worker jobs wait out 10 to 20 minute timeouts.

## 4. Open decisions (OPEN)
1. Does "entity piece" here mean the existing piece/ledger concept (one uid per piece, ledger authority) or a lighter placed-instance row? I lean to a **piece row in a ledger** so state is never ghost data. Owner to confirm.
2. Zoom tiers: how many (far: markers, mid: building boxes, near: full detail)? Starting proposal 3.
3. Exact sizes for people and buildings at both profiles (the worker derived 0.35 / 2x2x3 realistic and 3 / 12x12x20 big; not owner numbers).
4. Colours of the Death Star tiles are mine (station_tiles.pdl); owner may choose.
5. North direction and longitude zero in the Earth page cells: to be checked against `earth_moth_op` in M0.

## 5. Owner decisions and the order of work (2026-12-21)
**OWNER:** (a) "do it proper": Mothra base is placed as pieces on the Earth (path A, M1 then M2), not as a flat local page. (b) "we will start with a zoom in on mothra base, once we transplant it": the main game's first view is a close zoom on the base. (c) "we will change main character from voxel holding block to our makehuman holding block as well as any animation".
**Where the work stands (OBS 2026-12-21):** charlie is a PAGE of the earth-moth book, `planet_charlie` (copy of `planet alpha`, commit 6d4749599); it opens and starts in space like its siblings. A probe put a shrunk copy of the base's `geom3d.txt` (21 shapes, `geom_xform_op` scale 0.1 at cell 66,66) on that page and shot it with `camdir_op shot ... 66 66 180 -75 0 0 0 -49`: the camera came down to a curved horizon, but a control frame without the file looked the same, so NOTHING proves the globe draws page geometry (consistent with section 2). The probe file was removed.
**Order (each step leaves a tool and a harness case):**
1. **M1 `place_piece_op`**: a PIECE row (ledger, append-only) `PIECE | id | model | lat | lon | yaw | scale`; `latlon_cell_op` gives the cell; Mothra base = one piece whose model is the base's geometry. Proof: the cell at 66,66 / the ASSUMED base spot (25.50, -70.40) shows it; a wrong-lat control lands elsewhere.
2. **M2 engine**: a shape on the globe stands on the surface direction and keeps its size at close zoom; proof = close photos at 3 angles, `gpu_geo_dropped=0`. Engine code, shared renderer: one change, reviewed by the owner's harnesses before merge; an open board needs a NEW session to get it.
3. **Start view**: a data row for the page's first camera (target = the base piece), written through the camera director, not a hand edit.
4. **Main character, MakeHuman holding a block (PROPOSAL; READ of the facts, nothing built):** today the editor's player is a box-limb rig (`@.apps/rmmc/rigs/biped_anim.pdl`, evaluator `bv_rig_anim.h`, no skinning). MakeHuman bodies exist only as static meshes (`makehuman_grid_op`). Route: split the MakeHuman body into limb parts (the `anat_split_op` pattern), let a rig PART use a mesh (engine: `bv_rig_anim_draw.h`), parent the block to the hand part, keep the existing TRACK/STATE animation data, so the animations already written carry over; importer from glTF/FBX clips to TRACK rows is the free-worker task. Proof: photo of the figure holding the block in two poses.
**Open (owner):** the real position of Mothra base (placeholders 25.50, -70.40 and Tempt Island 23.00, -72.00 are mine); whether the player keeps the voxel body as a fallback.
