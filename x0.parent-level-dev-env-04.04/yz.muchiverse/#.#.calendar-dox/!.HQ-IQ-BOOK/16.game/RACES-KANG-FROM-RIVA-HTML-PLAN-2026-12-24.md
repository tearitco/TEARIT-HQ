# Races, page kang: a copy job from a friend's HTML racing game (plan, 2026-12-24)

Owner 2026-12-24: "a copy job from html to our .pdl events for a racing game, it includes cars, levels etc. Call the book `races` and the page `kang`. My friend made it for us to steal into our house so we could play together. We can outfit these cars with the same mechanics, and real drivers; there is a lot we can appropriate into events, FSM, concept banks as well. Put that on the todo and decide how to manage. Let me play race kang soon."

Labels: **READ** = read from the source file, **RAN** = I ran it, **GUESS** = inferred, say so. Status words: proven, building, planned.

## 1. The source (READ) and a caution
- File `/home/no/Downloads/Riva.html` (597 KB, "RIVA - Costa Vela", written 2026-12-24 by the owner's friend): the bundled **three.js** (MIT) plus the friend's own code, about 115 KB once split into lines (`/tmp/mf/races/riva_game_tail.js`, scratch, not in the repo).
- **Do not commit `Riva.html` or the split code.** It is the friend's work, this repo is now mirrored in a public archive, and nobody has asked the friend for a licence line. Derived FACTS (a car's horsepower, an event's name) are in the book; code is not. **Ask the friend** for permission to publish derived data and credit before the next public archive.
- Data found (RAN, read by me): five cars (`np` table: name, brand, engine text, hp 575 to 1080, top speed 309 to 367, 0 to 100 time 2.4 to 3.2, grip 0.96 to 1.13, dimensions, colour) and five events (`Us` table: three street races with an AI `pace` 27 to 29, two time trials with `target` 119 and 91, on three route objects `sn`, `Is`, `gc`). Now in `@.apps/races/data/cars.pdl` and `events.pdl`.

## 2. What exists today (M0, RAN 2026-12-24)
- Book `@.apps/races` (layout copied from the working Charleston book): `game.pdl` with one desk `kang`, `data/` (cars, events, the track definition), `ops/race_track_op.c`.
- `race_track_op <track.pdl> <desk dir>`: closed Catmull-Rom loop through control points, road cells, start line, `cells.txt`, `map.txt`, the sampled centre line and checkpoints in `route.pdl`, a start grid in `events.txt` (the sedan and the marine). kang today: 12 control points, a 1,007 m lap, 6 checkpoints (a PLACEHOLDER: the friend's real routes replace the points).
- **Engine limit found by running it: boards over 512 x 512 cells are rejected** (`bv_render_3d.c` maker load). My first kang was 760 x 460 and loaded nothing (`events_read=0`).
- The sedan and pickup rigs and the detailed skins (`car_skin_op`) are copied into the desk.

## 3. Reuse map (one authority per fact; do not write what exists)
| Need | Already in the house | Note |
|---|---|---|
| A drivable car with speed and fuel | `@.apps/vox/ops/vox_op.c` vehicles (`speed_um`, `rem_um`), case `rmmc_fuel` (46 checks, one stale check to fix) | the races car should BE a vox vehicle |
| Keys to verbs | `@.apps/rmmc/ops/rmmc_driver.c` (tails the key relay, plays verb pages) | copy the shape for `races_driver` |
| AI rivals on the road | `road_path_op` + `traffic_loop_op` + `traffic_events_op` (SF traffic) | rivals = cars with a `pace` along `route.pdl` |
| Car look | `car_skin_op`, rigs `sedan`, `pickup`, seated driver pose 20 | five friend cars need five skins (colour from `cars.pdl`) |
| Drivetrain and fuel | `mech_chain_op`, `ballistics_op` pattern (strike, muzzle, flight) | engine to wheel force as a chain; energy per litre as a RULE |
| Laps, times, medals | the ledger (append-only rows) | a lap row per crossing, derived best times, no state file (no ghost data) |
| Rules | D92: every rule is an op called by an event page | `race_op` (checkpoints, laps, finish), `race_physics_op` |

## 4. Milestones (each ends in a photo or a harness case; "plays" means a person can drive)
- **M0 (done):** the track exists on a board. NOT yet photographed: the first window was empty because of the 512 cap (fixed, being re-photographed).
- **M1 drive:** the possessed car moves with arrows through a `races_driver` (reuse `rmmc_driver` and a vox vehicle); a chase camera. Proof: a clip of a lap in first and top-down view (owner's film rule).
- **M2 race:** `race_op`: start line, countdown, 6 checkpoints, lap timer, finish, retry, best time from the ledger. Case with hand values.
- **M3 rivals:** AI cars along `route.pdl` at the friend's `pace`.
- **M4 the friend's cars and numbers:** five cars with their hp, top speed and acceleration as RULE rows; a drivetrain chain and fuel.
- **M5 the friend's real routes:** needs Grok job R1 (`RIVA-ANATOMY.md`). If a route exceeds 512 cells: 2 m per cell (and halve speeds), or desk chunks, or raise the engine cap (design-choice question, decision log).
- **M6 two players:** the friend and the owner on one track (the existing seat and relay model).
Honest estimate: M1 is the next work block, not minutes; I will not call anything playable before M1 has a clip.

## 5. Management decision (design-choice test)
1. One authority per fact: the book `races` owns tracks (pages) and its data; vehicle physics stays in `vox_op`; laps live in the ledger.
2. Modular: one page per track (kang first), tracks are DATA (`track.pdl`), cars are DATA (`cars.pdl`), rules are ops.
3. Scalable: the tenth track is a 12-line file; the tenth car is one row and one skin call.
4. Long term: the same cars get real drivers (hai pals) and the same mechanics as the gun and fuel work.
5. Cost: more files than copying the friend's single script, but the friend's JavaScript physics cannot run in our house (no JS, D92). Alternative rejected: embedding the HTML in a browser window (not ours, not an event, not testable by our harness).
Roles: **Grok** drafts data and docs (job R1 anatomy, B1 ballistics wiring) into a delivery folder; **free workers** draft bounded ops with a hand-valued judge; **Claude** installs, judges, photographs and commits.

## 6. TODO: what to appropriate from the friend's game (events, FSM, concept banks)
**Concept bank rows to write when each is built** (every concept names its op and case; BUILT only with a hand-valued case): tyre grip and the friction circle; aerodynamic drag 1/2 rho Cd A v^2 (the same formula as `ballistics_op flight`); power and top speed (P = F v); acceleration from the 0 to 100 time; weight transfer; slipstream; nitrous oxide (chemistry: oxygen release, energy); banking; day and night (sun position, the existing `rmmc_sun_op`); fuel energy per litre (READ gasoline about 34 MJ per litre; link to `rmmc_fuel`).
**FSMs to model as pages and ledger rows:** race (grid, countdown, racing, finished, retired), AI rival (follow route at pace, catch-up), event menu (free roam, garage, events, pause), camera (chase, bonnet, orbit; the friend has a C key), garage (car and paint choice: `colors` and `spec` rows).
**Things to read from the source (job R1):** road generation, banking, the grip and drift formula, nitrous numbers, the AI pace rule, medals, HUD fields (speed dial, minimap, progress bar).
**Where this list lives:** here (section 6 is the todo); a one-line pointer in `16.game/00-INDEX.md`. AGENTS.md and the roadmap index are the owner's and were not edited.

## 7. Next
Photograph kang (M0), then M1. Fuel and ballistics wiring ride in parallel as Grok drafts (jobs R1 and B1 posted, pending the owner's Approve in the co-lab window).

## 8. Update 2026-12-24 (later): two pages, smoothing, and the friend's anatomy
- **Two pages (owner: "i like the box voxel racer but i want the other also"):** `slug` is a verbatim copy of `kang` as built (cubes and voxel skins), `kang` is the smooth page. Both are desks of the book `races` (`game.pdl` n_desks 2); tracks are data (`data/kang_track.pdl`, `data/slug_track.pdl`).
- **Why it looked pixelly (corrected):** the window blits the engine frame 1:1 (`khtpm_core_render.c` comment at the canvas layout), so it is NOT upscaled; the blockiness is aliasing of hard box edges plus nearest-pixel textures. While the camera moves the engine also renders a reduced frame (`motion_lod_step`).
- **Smoothing built (SSAA):** `bv_gpu_raymarch.c` renders n times wider and taller at rest and averages n x n blocks (`bv_gpu_set_ssaa`, env `BV_GPU_SSAA` overrides); off by default so every other page is byte for byte unchanged. A page turns it on with a camera row `TP | render_ssaa | 2` (`kang/camera.pdl`). SEEN on a test window, same camera on both pages: kang has clean diagonal edges, slug shows stair steps and a white shimmer line along the hood (zoom in XO `0.kang-smooth-vs-slug-box-zoom-2026-12-24.png`). The improvement is real and modest: it smooths edges, it does not add detail or round the boxes (that needs real meshes, `geom3d`, next). COST: idle engine CPU 1.8 percent (kang) against 3.5 (slug) at rest; the extra GPU work happens only while a new frame is drawn and is NOT measured (n x n pixels); do not set 3 on a weak machine.
- **Grok job R1 delivered** (`13.agent-coms/GROK/DELIVERY-2026-12-24i/RIVA-ANATOMY.md`, `PHYSICS.pdl`), spot-checked by me against the source: every constant I looked up is there exactly (acceleration `31/acc`, throttle fall-off 0.46, coast brake 5.7, nitro +13 and speed cap x1.18, drag 0.47 on road and 4.7 off with the speed-squared terms 0.00061 and 0.014, slope 6.8, handbrake drag 7.4, steering `0.53/(1+v^1.59 x 0.0195)`, wheelbase 2.74, yaw-rate cap 1.69, side-slip damping 10.5 and 1.52, nitro tank 100 burning 22 per second, countdown -3.25 s, checkpoints every 240, rivals `pace + 2.55 x index - curvature x 23`). Grok's line numbers are one higher than mine; the values are right.
- **Big finding for M5:** the friend's roads are LITERAL control points: `sn` 41 points, `Is` 15, `gc` 9, as `[x, z, height]` on one line of the source. So the real routes feed `race_track_op` directly (the P rows), not a generator. The coordinates span about 1,000 units, so they need scaling for the 512-cell board.
- **Grok job B1 delivered** (`DELIVERY-2026-12-24i/BALLISTICS/`): a DRAFT of the opt-in `damage_model` wiring; one real finding: at the hangar's `range_max` 12 the old rule misses but `ballistics impact` still gives 9 hp, so switching the model on changes outcomes (the switch stays 0 by default); not installed, not yet judged by me.

## 9. M1 DRIVE built (2026-12-24 late): instant control, the friend's physics, cameras, dashboard

**What exists (all RAN, photos opened).** Opening `races` page `kang` or `slug` runs the hook row of `rpg-edit-hq/board/page_hooks.pdl` (`races_enter_op`, once per engine session and page, case `races_enter` 7/0). It regenerates the start grid (`race_track_op`), then starts `races_driver` through `kh_spawn.sh`. The driver turns In: ON, shows the banner, takes the car with `]` (closed loop, and again whenever the state is empty: a page change clears possession) and steps the friend's model from `@.apps/races/rules.pdl` (RULE rows from Grok R1 plus three steering rows read by Claude) with the car row of `data/cars.pdl`. Pure module `ops/race_physics.c` (text-include), CLI `race_physics_op`, case `race_physics` 9/0: Veloce S 0 to 100 km/h = 2.99 s, Kestrel R 3.35 s, top speed = the car's own, 71 deg/s at 20 m/s (hand values from an independent awk integration; a mutant doubling the accel constant fails; unknown car exits 3, missing rule exits 9).
**Keys:** up gas, down brake and reverse, left and right steer, space handbrake. `y` first person, `u` third, `o` top-down all still work while driving. Nitro is in the model but has no key yet.
**ENGINE changes (all default off, each a row in the page `camera.pdl`):** an events.txt row may carry two extra fields `fx fz` (11 fields): the boxes shift by those decimals, so the car glides; the facing is still one of four. `TP | bird_follow | 1` makes the top-down view follow the possessed token; `TP | bird_height | 28` sets its eye height; `TP | bird_down | 1` locks it to straight down. A page `view.pdl` (`view_fog_start=200`, `view_fog_end=520`) lifts the house fog of 48 cells, which swallowed a 45 m top-down eye (a blue disc on clouds).
**Dashboard:** the driver writes `<pkg>/pieces/display/hud_lines.txt` (`l0=` to `l3=`: trip and heading, surface and pedal, top speed, speed): the engine draws it bottom right while something is possessed. The editor's inventory strip is an OWNER PREFERENCE shared by every window (flag `hb`, `rpg_edit_hq toggle hb`): never flip it from a driver. The game-bar feed `gmbar_*` was tried and never drew on this page; do not retry it without finding why.
**Ledger and caps:** `<desk>/race_ledger.txt` gets `INPUT` rows on change and `POS` every 2 s while moving, renamed to `.old` above 128 KB (about 40 bytes per row, under 100 KB per hour of driving). The driver ends when the engine process of its session is gone (it matches the session folder's name in `/proc/*/cwd`: an exact path match leaked drivers).
**Traps found:** (1) a driver that reads its start from `events.txt` inherits the last drive: the hook regenerates the grid first. (2) The default bird's eye keeps the previous pitch and a 12 m eye. (3) `auto_possess=` only works on a page with an `xelector_01` row; races has none. (4) The `]` key lands on the driver `eli` or the car (both are bodies): either drives, the camera follows the same cell. (5) The map edge is a wall (the car drove off the grid into nothing before).
**NOT done (honest list):** the 2D view (`p`) shows one tan tile on blue, not the map: the owner wants the rpg-pet style tile view, so the next step is to read how the petslike 2D board draws its map and feed it this one. The chase camera does not turn with the car's heading (q and e turn it by hand). Possession lands on the driver, not on the car. Nitro has no key. No laps, rivals or fuel yet (M2 to M4). The `.old` ledger is not in the growth-standard table yet.
