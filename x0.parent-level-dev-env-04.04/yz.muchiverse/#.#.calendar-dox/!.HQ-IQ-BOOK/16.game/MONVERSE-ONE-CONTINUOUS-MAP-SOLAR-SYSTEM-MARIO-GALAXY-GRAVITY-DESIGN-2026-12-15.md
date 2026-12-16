# MONVERSE: one continuous map, the real solar system, Mario Galaxy gravity (design + first pieces, 2026-12-15)

Owner, 2026-12-16: the Minecraft-style play world is a planet you can walk around, Mario Galaxy style, not a flat map with a teleport to a globe. Scale is a display scale, not real kilometres. The ground must use the ETOPO hills we already have. Recommendation, and what was started: a new PAGE `planet` on the existing book `earth-moth`, not a new book. Page `earth` stays the reference ball. Page `planet` is a copy of that desk (same cells, same heights). Walking off one side and coming out the other, and "down" toward the centre, are not built yet. They are the next play rules, as ops, on this page.

Owner, 2026-12-15: "you used a round planet + teleport to flat land; I wished both could be on the same solar system map, that is the ultimate goal. Use Mario Galaxy as inspiration. /Downloads/hlorenzi.github.io.html: it is easy. Make a model of OUR solar system, with the height-accurate Earth we have in the house, the Moon, Mars, a space station, and show a black hole (Sagittarius A*) and our Sun with accurate orbit physics. NO TELEPORTS. Everything on ONE map. A new map if you need: MONVERSE. Swarm it on debil with free workers." Status: design plus first verified pieces; the continuous renderer is NOT built.

## 0b. Reuse, read 2026-12-16 (do not write a third block engine)

Two apps already split the job. The planet page should call them.

**Earth and the round body** (`@.apps/earth-moth/ops/earth_moth_op.c`, READ):

- Heights: `#.NNEST_ASSETS/rta-sources/earth-moth/ETOPO5.DAT`, 4320 by 2160, big-endian int16. `elev_at` samples it. `desk` writes the page. Page `earth` is that ball. Page `planet` is a copy of that desk.
- Art is Mineclonia, not Mojang. The texture root is `#.NNEST_ASSETS/mineclonia/mods` (`MINECLONIA-ASSET-SOURCE-LOCATION.pdl`).
- Verbs that exist: `formula`, `pages`, `desk`, `spawn`, `step n|e|s|w`, `rim`, `animals`. `step` walks the disc. A step that would leave the disc reflects through the centre (east/west keeps the latitude; north/south crosses the pole onto the other meridian) and prints `wrap=1`. RAN 2026-12-16: from grass `154,26` one east step printed `wrap=1` and `step=45,26`. Both cells are open land. The bottom bar title while Play is on is `Sphere walk`. No new book: this is still `earth-moth`, so the hills stay. A free-worker draft was not used for this function; the proof had to run on the real op against ETOPO5.
- Moon, mars, and solar are the same writer (`pages`). `planet_ball_op` is the shared ball formula.
- The 72-cell ringed dome is page `backup`. Leave it.

**Minecraft play** is two layers. The sprint design is `16.game/GAME-MECHANICS-SPRINT.md` section mcl-hq (break, place, hotbar, gravity, craft, hunger, mobs, day). What is actually compiled:

- `@.apps/mcl-hq/ops/mcl_hq.c` verbs `mine`, `place`, `hold`, `craft`, `bag`, `recipes`. A dig or build is an event row. The world is the BLOCK rows of rooms, not the ETOPO ball. This is the flat room prototype.
- `@.apps/vox/ops/vox_op.c` is the play set to call: `walk`, `face`, `jump`, `mine`, `place`, `craft`, `eat`, `give`, `wait`, `sleep`, `bag`, `hunger`, `status` (day and light), `fire`, `light`, plus the vehicle verbs. The ledger is the authority (`replay` refuses a hand edit, exit 14). The desk is a projection (`desk`).

**Do not use** `@.apps/tearit-map` for this. `16.game/TEARITIZATION-FORWARD-GUIDANCE-2026-11-23.md` section 0: that book stays the civ slice. No break stages and no new generator there.

**The join, not built:** page `planet` keeps the earth-moth desk (hills). Break, place, and the hotbar are `vox_op` rows. Wrap-around and "down" toward the centre are still missing. They are a walk rule on this page, not a new app.

## 1. What the Mario Galaxy demo does (READ from the owner's download, hlorenzi: gravityMesh.js, objPlayer.js, objLaunchStar.js, objCamera.js)
- Gravity is not "down": it is a VECTOR FIELD defined by the surface. `gravityMesh.getGravity(pos)` finds the nearest surface patch and returns its normal (a cross product of two bezier tangents), so "up" is the local surface normal.
- The player keeps its own `gravity` vector; speed is projected onto the plane perpendicular to up (`vec3.projectOnPlane`); gravity accelerates along it (`gravityForce` 0.05 per step); the body and the camera re-align their up axis to -gravity.
- Launch stars carry the player between planets along smooth bezier paths (`objLaunchStar.launch(path1, path2)`): travel between bodies is a CONTINUOUS FLIGHT, never a cut. For true spheres the field is simply radial: up = normalize(pos - planet centre).

## 2. Why our engine cannot copy it directly, and the trick that works
Our 3D engine draws vertically extruded shapes (BOX with a yaw only, CYL, PRISM, SEG) with the camera always "up = +Y", and one height per ground column. It cannot tilt a shape or the camera onto a sphere. So the tilt is done in DATA: a pure function emits the page in the PLAYER'S LOCAL FRAME every tick (a floating origin): `monverse_op frame <state>` -> geometry rows -> the desk the live window shows. In that frame "up" is always engine +Y, and the world is what rotates, as in No Man's Sky.
- **Near field (under your feet, 0 to a few km):** the nearest body's surface as a heightfield in the tangent plane, height = terrain(lat, lon) - d^2 / (2R) (the horizon curves away, visible on small bodies), from the real height data (Earth ETOPO5, below; Moon and Mars TBD). Walking, driving and the existing title_step rules work on it (walk glyphs from the same rows).
- **Mid field:** other bodies as faceted globes (the `globe_op` stacked-prism globe, 290 shapes) whose colours are sampled from the heightmap through the rotation into the local frame, so a continent faces the right way from any direction; the number of facets follows the apparent angular size (a LOD ladder row set, job `mv_lod`).
- **Far field:** the Sun and bodies as discs and specks, the Sgr A* accretion disc as a flat ring, stars as points; at most 2048 shapes per page today.
- **Closest:** ships, stations, buildings (geometry rows; the station model is job `mv_station`, the X-wing and pilots exist).
- **No teleports:** the ship has ONE position in ONE root frame (metres, f64); crossing from "near Earth" to "near the Moon" is just moving, the builder swaps what it emits as distances change; a body's surface and its sky are the same world.

## 3. Real data in the house
- **Earth heights:** `#.NNEST_ASSETS/rta-sources/earth-moth/ETOPO5.DAT` = 4320 x 2160 int16 (5 arc-minute), 18,662,400 bytes, exactly the expected size; the app `@.apps/earth-moth` already builds "a full ball of the ETOPO world" (`ops/earth_moth_op.c`, read its loader `load_etopo`); also rmmc `newgame.pdl` and civ-snes use it. Reuse, do not re-derive.
- **Moon and Mars heights:** NOT in the house. Public domain NASA sets exist (LOLA for the Moon, MOLA for Mars, 4 pixels per degree grids are small); a worker with network access must fetch, convert to the same int16 layout and record size, source URL and licence in a manifest row. Downloaded files are untrusted data: separate folder, hash, never run.
- **Orbits:** `monverse_bodies.pdl` (real elements) and `ops/kepler_op.c` (built here, case `kepler` 11/11): two-body Kepler orbits as a pure function of the clock. Seed bodies: Sgr A*, Sun, Earth, Moon, Space Station, Mars, S2. Observed Kepler checks against real periods: Earth 0.000 percent, Moon 0.136, ISS 0.155, Mars 0.002, S2 2.07. Hand values (independent awk): Earth perihelion 1.470983e11 m, aphelion 1.520974e11 m, Kepler year 365.257 d, Sgr A* Schwarzschild radius 1.269e10 m (4.297e6 solar masses), S2 period about 15.7 yr (real 16.05).
- **GAME CONVENTIONS, said not hidden:** one parent per body (no n-body, no perturbations); the Sun's orbit about Sgr A* is a slow circular orbit (reality: the galaxy's mass dominates, about 225 million years); bodies are drawn at display sizes in the mid and far field.

## 4. One physics (reuse)
`gravity_op` and `planet_scale.pdl` (1 cell = 2 m, g = 9.81) already give ground, air and ship the same law on the home-planet game scale (R = 83 km). MONVERSE needs the SAME law at real scale: g(r) = GM / r^2 from the BODY row's `gm` and `radius_m`; vehicles, planes and ships read it; escape and orbital speeds are derived. The scale gap (a game-sized planet vs the real one) is a decision for the owner: either rescale the bodies (a labelled "display solar system") or keep real sizes and use the LOD ladder; the data rows allow both.

## 5. Work items and who (free workers on debil, judged by scripts; Grok carries them)
| Job | State | Judge |
|---|---|---|
| `kepler_op` + `monverse_bodies.pdl` seed | BUILT, case kepler 11/11 | hand values |
| `mv_bodies`: the full Solar System table (Mercury to Neptune, 11 moons, Pluto and Charon, Ceres, Halley) | queued on debil | `kepler_op check` + tolerance caps (a worker cannot loosen them) |
| `mv_lod`: the LOD ladder as data | queued on debil | script: contiguous bands 0 to 180 degrees, detail never shrinks |
| `mv_station`: a space station (ISS dimensions) | queued on debil | `geom_check_op` against real dims |
| `monverse_op frame`: the local-frame page builder (near field from ETOPO5, mid field globes with rotated colour sampling, far field discs, ships) | NOT built | a case that a fixed state gives the same bytes, a rotated state gives rotated colours, a shape-count cap |
| Mario-Galaxy gravity for the player: radial `up`, tangent-plane movement, the camera up follows | NOT built (rules as ops, D92) | hand values on a small sphere |
| Moon and Mars heightmaps | NOT fetched | size, hash, manifest |
| Live camera as an ENTITY at the helm of a ship (owner: the camera is the pilot) | NOT built: the film shows it, the live editor does not | photo of the real window |

## 6. Engine limits that touch this (observed)
2048 shapes per page (a 16384 diff with screen-tile binning exists, unvalidated); 512-cell page width in the engine; one height per column; glass renders opaque; distance fog hides far bodies; no tilted shapes (so the local-frame trick above).
