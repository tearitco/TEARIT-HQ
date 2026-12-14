# Engine scale (GTA and Minecraft tricks), traffic, car damage and WANTED: design (2026-12-14, claude; DESIGN only, nothing here is built)

**SAID (owner 2026-12-14):** the city is the **hybrid** (voxel city, true-shape vehicles); "make sure our engine is powerful and scalable, doing tricks GTA / Minecraft do"; traffic; "car damage and cops quickly (wanted)"; loading a clone with more than one clone file shows a **choose page** (BUILT today, see section 6). Companion: `08-roadmap/STATUS-AND-ROADMAP-TO-CAR-CITY-2026-12-14.md`.

## 1. The rule that makes scale possible here: derive, do not store

Both games scale because most of the world is **not simulated and not stored**: it is generated from a seed and a position, and only what the player changed is kept. That is already our law (the ledger holds what players DID; everything else is a projection). So the city, the traffic and the pedestrians are **pure functions of (seed, chunk, time)**; the ledger holds only player acts (a car stolen, a wall broken, damage, a wanted level). This is the same shape as the +fx rate model (a derived series, no state file).

## 2. The tricks, and what each one means for our engine (READ from how those games are known to work; MEASURE before adopting any)

| Trick | Used by | Our version | Where it lands |
|---|---|---|---|
| **Chunks** (a fixed square of the world loaded and dropped as a unit) | Minecraft | page = chunks of 16 x 16 cells; city generated per chunk from `seed + chunk id` | `city_gen_op` writes one chunk at a time |
| **Streaming radius** | both | keep N chunks around the camera, drop the rest; the ring moves with the clone | the page switch + a chunk loader op |
| **Culling** (frustum, distance, occlusion) | both | skip chunks and shapes outside the view; the GPU shape cap (64) is spent only on what is near | a cull pass before `geom_gpu` upload |
| **LOD** (less detail far away) | both | far buildings = voxel columns only; near vehicles = true shapes; far vehicles = a coloured box | hybrid, as decided |
| **Greedy meshing / merging faces** | Minecraft | merge equal voxel faces so a wall is one quad | only if the voxel path becomes the bottleneck (measure) |
| **Heightmap + column storage** | Minecraft | already the terrain model (one height per cell) | exists |
| **Instancing** (many copies of one model) | GTA | many cars = one model + a list of transforms; the shader reads a buffer, not 64 uniforms | the engine change that lifts the 64 cap (needs a weak-GPU measurement) |
| **Spatial hash / grid** (find what is near in O(1)) | both | one grid over the page cells for collision, traffic neighbours, cops | `geom_cells` is already a grid; add an entity layer |
| **Traffic and pedestrians are fake until near** (spawn only around the player, despawn behind, density by district) | GTA | traffic cars exist only inside the streaming ring; positions derived from `seed + t` along the road graph; they become real shapes only when near | `traffic_op` (section 3) |
| **Only tick what is near** | both | far chunks do not tick; time catches up by the derived formula when you arrive (no catch-up simulation) | a design consequence of section 1 |
| **Fixed timestep, render decoupled** | both | the live tick already runs at `live_fps` 10; logic at its own rate | exists |
| **Object pooling** (reuse, do not allocate) | both | reuse a small pool of vehicle slots | C ops already use fixed buffers |

**Before any of this: a benchmark harness (NOT built).** A case that renders N shapes / M voxel chunks at a fixed camera and records frame time and CPU (producer state next to the number, the AGENTS rule), so each trick is adopted only when it moves a measured number, with a control that does not. Order: measure the voxel city at 4, 16, 64 chunks first.

## 3. Traffic (the traffic page, then the city)

- **Roads** are data: segments with a lane count and speed, nodes with a light FSM (`ROAD`, `NODE`, `LIGHT` rows). The city generator emits them with the buildings.
- **A traffic car is derived**: position = a function of (seed, car id, t) along a route over the graph; **no state file**. It becomes a real shape only inside the streaming ring.
- **Proof (the plan's own, can fail):** a seeded run of N cars for T ticks gives **zero overlaps**; a light stuck on green for one axis **must** make the run fail (negative control).
- A rule (right of way, stopping) is an **op** called by event pages, numbers in RULE rows (D92, section 17 standard: name the real process, label GAME CONVENTIONs).

## 4. Car damage (a rule, an op, ledger rows)

- Rows: `DAMAGE | vehicle | part | amount | cause | tick` (append-only, hash chained). **Health is derived** by summing damage per part (body, engine, tyres, glass), never stored.
- Causes are rows too (collision with a cell, with a car, a shot, a fall), and the amount is a pure function of the **impact speed and the mass of what was hit** (kinetic energy, a real quantity, named in the log). GAME CONVENTION (labelled): the part thresholds (tyre bursts at X, engine smokes at Y, fire at Z, wreck at 0).
- The picture follows health: dents are a second shape layer on the car (a shorter or darker BOX), smoke is a particle emitter (the engine has none yet: cost to measure), a wreck is a different `VTYPE`.
- Repair is a mission/garage verb that writes a `REPAIR` row (costs tears); the garage page shows condition next to the type in the stats screen.
- Proof: two cars at known speed and mass give the hand-computed damage; a stationary bump gives 0 (control); replay equals the live result.

## 5. Cops and WANTED

- Rows: `WANTED | clone | level | reason | tick`. **The level is derived**: crimes add heat by a RULE table (damage to a civilian car, a stolen car, a hit and run), heat **decays with the clock** while out of sight (a pure function of the last crime tick and the line of sight rows), and the star level is a threshold on heat (GAME CONVENTION: thresholds in RULE rows).
- **Cops are traffic cars with a different goal**: the same derived-route machinery, but the goal is a pursuit FSM (patrol, spot, chase, ram, give up). They spawn only inside the streaming ring (the GTA trick), roadblocks are shapes placed ahead along the route.
- A mission and a bust: caught = a `BUSTED` row (lose tears or the car; a design choice, below), escaped = heat decays to 0.
- This is the first thing that needs **an entity that reacts to the player**, so the pursuit FSM is built as an op, a harness case with a scripted chase (a cop closes N cells per tick; escape when out of sight for T ticks), and an event page; NOT hard-coded.
- No real cash anywhere: fines and bribes are game tears only (game values, no cash value, no cash exchange).

## 6. Loading a clone: the choose page (BUILT 2026-12-14)

**What the owner asked:** a person may have more than one clone file, so LOAD CLONE shows a page to choose from, "as an href to the next layout page, or however the house does that".

**What the house does (reused, nothing invented):** a choice is a **page of hotspots** (the same kind as the menu pages). Built: `title_op clones` writes `state/load_clone.pdl` (a PROJECTION of the ledger: one hotspot per living clone, the active one marked `*`, BACK to the base menu; "no clones yet" when none), the driver runs `room_op build` into the page `load_clone` each time the clone arrives, and a hotspot with the verb **`pick`** makes that clone the active one (`ACTIVE` row) and **resumes it where it stood** (a clone left on a menu or the chooser resumes on the base). LOAD CLONE (title page) and CLONES (menu) both `goto` the page; the web copy has the same page and verb in `game.js`.
**Graded:** `title_cars` 36 of 36 (hand values: a second clone costs 1 tear, tears 5 to 4; the chooser lists "Test (c1)" and "Second (c2)"; picking clone 1 puts it at its own place on the base; clone 1 is the active one; no tears move on a pick) and `web_mothra` 28 of 28 (the C driver and `game.js` give byte-identical ledgers through the same second-clone and pick relays).
**Not built:** a clone file import from disk in the browser version for the chooser (the web save is one ledger in `localStorage` plus a download button; several named save files are a later step), and a delete clone from the chooser.

## 7. Order (my recommendation, each step ends in something you can see or measure)

1. **Benchmark harness** (measure the voxel city and the shape cap on this machine and on a weak GPU). 2. **`city_gen_op`, one chunk, deterministic** (same seed same bytes). 3. **Streaming ring + cull** (a camera walks; chunks appear and vanish; frame time stays flat). 4. **Roads + lights + traffic cars (derived)**, the zero-collision proof with the stuck-light control. 5. **Enter / drive a car** (trip model, `ROADMAP` phase B). 6. **Damage** (section 4). 7. **Wanted and cops** (section 5). 8. **Instancing** only if step 1 says the 64 cap is the wall.

## 8. Decisions I need

(a) Caught by the cops: lose tears, lose the car, or respawn at the base with a mark? (b) How many stars, and how fast heat decays (my default: 3 stars, decay in about 60 s unseen). (c) Is damage visible on the model at first or only in the stats? (d) Is the city a fixed seed (one Car City for everyone) or per clone? (my default: fixed seed per world, so friends share the same city). (e) A particle system for smoke and fire: a measured engine addition, yes or later.

## 9. OWNER DECISIONS (2026-12-14, later) and the answers to section 8 (SAID; the rest I took with the hybrid default)

| # | Question | Decision |
|---|---|---|
| a | Caught by the cops | **GTA style:** BUSTED goes to the **jail**; KILLED by a cop goes to the **hospital**. Both are **separate pages teleported to** (like the garage and traffic pages). You **lose some tears and some items** (rows `BUSTED` / `KO` with `place`, `tears_lost`, `items_lost`; the amounts are RULE rows, a GAME CONVENTION; items stay a hook until the bag exists: tears now, `ITEM_LOST` rows when the ledger has a bag). Time served is derived from the clock, not a counter. |
| b | Stars, decay | **3 stars; heat decays in about 60 s unseen** (my default, accepted), numbers in RULE rows. |
| c | Damage visible? | **Yes, visible, GENERIC for now** (a dent layer on the car plus smoke), with the **concept banks** holding the damage vocabulary. **Must scale** to realistic, **building-material-based** damage later: so it is **kept open and marked** (section 10). |
| d | Seed | **One fixed seed per world** (friends share the same Car City). |
| e | Particles | **YES, as soon as possible.** |
| swarm | Workers | free workers, **two at a time**, to see if the machine copes (load and temperature recorded below). |

## 10. Damage is "GENERIC V1" and built to grow (the ladder; every rung is data, never a rewrite)

A `DAMAGE` row carries **`part`** and **`material`** from day one, even when v1 only ever writes `generic`: `DAMAGE | vehicle | part | material | amount | cause | tick`. Health is still DERIVED from the rows, so a later rule changes the derivation, not the ledger.
- **V1 generic (now):** hit points per part, amount from speed and mass, the same for every material; dent shapes and smoke.
- **V2 per-material tables (concept bank rows):** strength, brittleness, flammability, per material (steel, glass, brick, wood); the same impact gives different damage; glass shatters, wood burns.
- **V3 energy and fracture:** damage from the kinetic energy actually transferred (a real quantity), parts that break off as separate shapes; fire spreads by the particle emitters.
- **V4 structures:** buildings made of materials take damage by the same rule (a wall of brick vs a window), the voxel city chunks carry a material per column; collapse by support (a later, measured step).
Every rung is MARKED where it is used (`GENERIC V1` in the comment and in the page), so nobody mistakes the simple rule for the final one (AGENTS.md: label GAME CONVENTION).

## 11. Particles (the first build, ASAP)

**Law: derive, do not store.** A particle is a pure function of (emitter row, number k, time t): birth = k*1000/rate, position from velocity and gravity and the age, size and alpha by life fraction, the jitter from a hash of (seed, k), never a random number or a stored list. So a smoke column over a wrecked car costs a few rows and no state, the same replay gives the same smoke, and two machines see the same particles.
**Rows:** `PKIND | kind | vx | vy | vz | gravity | life_ms | size0 | size1 | spread` and `EMITTER | id | kind | x | y | z | rate | seed`. Op: `particle_op <file> <t_ms>` prints the live particles (`P | id | k | x | y | z | size | alpha`), refuses a runaway count (more than 512 live per emitter).
**Build order:** (1) the op by a free worker, judged byte for byte against hand values (job `particle`, running); (2) a harness case; (3) the **engine draws them** (mine): first as soft spheres in the raymarcher through a SEPARATE small array (not the 64 shape cap), measured for frame cost with the live tick; if the GPU path is too dear, a cheap overlay in the window; (4) emitters attached to a car's damage (smoke from the engine part) and to fire; (5) the web copy (a JS twin of the op, a parity case).
**Cost rule:** a cap per page (512 live in all), emitters only inside the streaming ring (the GTA trick); the cost per frame measured with a browser open and written next to the number.

## 12. Planned tricks, stored here as the roadmap list (each adopted only after a measured number moves; see section 2 and the benchmark harness)

1. benchmark harness (frame time and CPU, producer state next to the number) 2. `city_gen_op` chunks (deterministic; job `city` running) 3. streaming ring + cull 4. LOD (voxel far, shapes near) 5. derived traffic (seed + t) 6. particles (section 11) 7. damage V1 then the ladder (section 10) 8. wanted, jail and hospital pages 9. instancing (lifts the 64 cap) only if the benchmark says so 10. greedy meshing only if voxel faces become the wall.

## 13. PARTICLES: BUILT (2026-12-14, claude; offline on a scratch copy, NOT yet on the owner's live editor)

**What exists.** (1) `@.apps/0_the_title_screen/ops/particle_op.c` (a free worker's draft, read and fixed: the loop starts at the first live particle) and the presets `particle_presets.pdl` (fire, smoke_black, smoke_white, spark, dust, steam, ember, each with a comment naming the real process; drafted by a free worker ON THE MAC). (2) The ENGINE: `&.widgits/board-viewer/ops/bv_particles.inc` (the same rule as the op, a pure function of the clock, nothing stored), the desk file `particles.pdl` (page `mothra_base` has a burning-barrel demo and a steam pipe, `base_particles.pdl`), a separate small array in the shader (`u_np`, `u_pp[128]`, `u_pc[128]`: soft translucent spheres drawn far to near, NOT the 64-shape cap), the live tick (a desk with particles asks itself for frames like a SPIN does). (3) PCOLOR rows (looks only, particle_op ignores them). Ground truth: `z` is an ABSOLUTE height in levels (the deck top is 2.95; the first try at z 0.6 was inside the deck and invisible).
**Graded.** Case `particle_op` 24 (hand values, refusals, a 100-hour-old world), case `bv_particles` 47 (the engine's rule equals the op's byte for byte, 3 files x 14 times from 0 ms to 1 hour; a different seed differs), case `particle_gpu` 5 (the real GPU shader, headless: a red particle on the centre ray gives 255,0,0, alpha 0.5 the exact half mix, far pixels / alpha 0 / part_n 0 byte-identical, a particle BEHIND a cylinder not drawn while the same one IN FRONT is, the edge soft; a mutant that moves the particle off the ray FAILS the same checks). The geometry cases are unchanged: geom_gpu 7, geom_load 14, geom_ray 20.
**Looked at.** A real scene picture from the engine (scratch copy of the live session, `scene_shot.sh` with the new `SHOT_SHADER`): at 0 s an orange fire glow, a dark puff and a spark on the deck; at 5 s (the `particle_t_ms` photo knob) a black smoke column spreading as it rises, the fire glow at its base; the red test sphere at the helipad was drawn BEHIND the helicopter body (occlusion in the real scene). Pictures: XO `32.Dec/dec-14/2.*`.
**Cost (rough, this machine, headless, 320x240 readback included, noisy): 128 particles add about 0.3 to 0.5 ms per frame; scaled to the engine's 1430x764 picture (14x the pixels) about 5 to 7 ms at the cap. The LIVE window cost with a browser open is NOT measured yet (needs a new board session).** Cap: 128 per frame (the nearest are kept), and an emitter with rate*life/1000 above 512 is skipped.
**Traps (found by this build).** (1) A board session carries its OWN `bv_raymarch.frag`: a shader change never reaches a picture without `SHOT_SHADER` (scene_shot) or a NEW session. (2) The engine's `project_root` is the SESSION copy, `focused_project_root` is the game's pc-hq: a `cfg:` knob must be read from the second. (3) A first picture with nothing in it was my emitters being inside the deck (z), not the renderer: put a giant test emitter somewhere visible first, then shrink. (4) A HUD-less GPU unit test with hand values found a wrong check of mine (the centre pixel was sky, not floor) before any picture did.
**NOT built.** Emitters attached to a car's damage (smoke from the engine part), fire spreading, wind, particles lit by lights or casting shadows, the web copy (a JS twin and a parity case), the CPU render path (particles are GPU only), a per-chunk emitter ring for the city, an instanced path beyond 128.

## 14. Jail and hospital: BUILT as ledger rows and pages (2026-12-14); the cops that call them are NOT
Decision (a) of section 9 is implemented as `BUSTED` / `KO` rows and the `jail` / `hospital` pages (how-to section 10 of the title-screen doc; cases `title_arrest` 14, `web_arrest` 6). Open: time served (a clock rule), the items column (a bag), and the wanted level and cops that decide when to call `arrest`.

## 15. LIVE on the owner's editor (2026-12-14, restarted with the owner's OK: "DO THE RESTART")
**Done:** the four editor processes were ended by exact pid and `@.apps/rpg-edit-hq/button.sh run` started it again; the window came back at the recorded place (x=140, y=96, 1844 x 925); `cmp` of `/proc/<engine>/exe` with the installed binary is identical and the session shader is the new one. **Looked at:** a real frame dump (`dump_frame_png_op`, the window id passed in HEX) shows the black smoke column and the fire glow on the deck in the live editor; two frames 4 s apart differ (it moves by itself).
**Cost, measured live (20 s of /proc deltas, a browser running with 33 processes, load about 1.0 to 1.4):** engine 18.7% of a core, projector 3.6%, window renderer 3.6%, manager 0.9%, other renderers 1.0%: about 27% in all, the SAME as the rotor alone measured on 2026-12-13 (27%): the frame rate is capped by `live_fps` (10) so the particles cost little on top. A scene with more emitters costs more; the cap is 128 particles.
**Traps:** the window id of a khtpm window is found by SIZE (no name, no pid); `dump_frame_png_op` wants it in hex; xdotool's `--shell` output must be re-evaluated per window (an awk filter leaked variables between windows and listed 80 x 80 icons).

## 16. THE MECHANICS SWARM (2026-12-14; owner: "use free workers and swarm those mechanics"): six pure ops, drafted on the Mac, all graded
Every mechanic is ONE small op + data rows + a hand-value case (the mechanics-as-ops standard, D92). Workers ran up to three at a time ON THE MAC (the Mac load stayed about 2.0, this machine about 1.0 to 1.4, no guard action); all but one were accepted by the FIRST model (repair needed the second). Each file was read line by line; the changes I made are in each file's header.
| Op | Rule (all pure, nothing stored) | Case |
|---|---|---|
| `damage_op` | health = max - sum of DAMAGE rows per part; impact damage = floor(E / material strength), E = 0.5 * reduced mass * v^2 (GENERIC V1) | `damage_op` 12 |
| `repair_op` | tears = ceil(lost hp / hp_per_tear), a WRECK doubled; reads damage_op's text output | `repair_op` 8, `mechanics_repair` 5 |
| `wanted_op` | heat = sum of crimes up to t - decay since the LAST crime; stars from STAR rows (3 stars, about a minute) | `wanted_op` 8 |
| `cop_op` | one step of a pursuit FSM read from DATA (first matching row wins, else stay) | `cop_op` 8 |
| `traffic_op` | position along a closed loop = f(row, t); `check` reports the first overlap (a catching car is found at 34000 ms) | `traffic_op` 13 |
| `light_op` | GREEN / YELLOW / RED = f(row, t); `conflict` reports a badly offset light (the "stuck light must fail" proof) | `light_op` 11 |
**Composition (no shared code):** `mechanics_chase` 13: crimes -> `wanted_op` stars -> `cop_op` pursuit state -> `title_op arrest` -> BUSTED row -> jail page (19 tears -> 16), with a control (1 star at distance 2 keeps chasing); `mechanics_repair`: damage -> repair. **My changes to the drafts:** damage_op (`%.15g`, a negative damage refused, a material strength of 0 refused), repair_op (two vehicles in one file refused), traffic_op and light_op (a trailing comment is stripped). **Test traps found:** a hand oracle of mine printed the distance inside a segment instead of along the loop (caught against my paper values before any worker saw it); a `sed` that silently did not apply (repair) was caught by its negative case; a `sed` delimiter that appeared in the text (twice) left two headers unchanged.
**NOT built (honest):** the EVENT PAGES that call these ops from the game (a mechanic is only a tested op until a page calls it), the registry rows, a driver that moves cops and cars in the world, junction logic, damage visible on the model (smoke from the engine part is the planned first use of the particles), items lost on arrest, time served.

## 17. THE LOT PAGES (2026-12-14, owner: "populate a bunch of different car designs in a lot, then buildings; don't get ahead, no traffic yet")
- **Car lot** (page `lot`, 40 x 28 cells, `lot_geometry.pdl`): 12 designs (hatch, sedan, coupe, pickup, van, bus, SUV, jeep, taxi, police, box truck, armored), 4 shapes per car (2 axle-wheel boxes, body, glass cab) plus 5 details = 53 shapes. **Building lot** (page `buildings`, 40 x 30, `buildings_geometry.pdl`, drafted by a free worker on the Mac, judged by geom_op): 10 designs, 32 shapes. Both are linked by teleport hotspots (garage -> lot -> buildings) and are PHOTOGRAPHED: XO `4.`, `5.`, `6.` pictures (scene_shot on a copy with the desk name changed in the copy's `pieces/world_01/state.txt`, the live editor untouched).
- **TRAP, found by looking: the engine draws at most `BV_GPU_MAX_GEO` = 64 true shapes per page and DROPS THE REST SILENTLY** (geom_op and the case suite pass with more). The first lot had 77 shapes and the last two cars (box truck body, armored car) were missing; the scene report line `gpu_geo=<n> gpu_geo_cap=64` shows it. Keep a page at or under 64, or raise the cap with a matching shader array change (8 vec4 uniforms per shape; 128 shapes would be 1024 vec4, at the GL limit of many GPUs). A page of many repeated cars wants instancing or a streaming ring, not more uniforms (see section 7 on streaming).
- **Not built:** traffic (owner: not before the lots), vehicle rows and driving for these designs, building interiors, collision for the new cars beyond geom_cells.
- **RESOLVED the same day (owner: "we can change the engine, think ahead, make it clean"):** the shapes no longer live in five 64-entry uniform arrays. They are a **data texture** (`u_gtex`, RGBA32F, texture unit 8, 8 texels per shape, ONE ROW PER SHAPE, 256 rows, layout in `bv_raymarch.frag`), re-sent every frame by `bv_gpu_raymarch.c`. A page may now hold **up to 4096 shapes** (`BV_PAGE_MAX_GEO`); the GPU takes at most **256 per frame** (`BV_GPU_MAX_GEO`): when a page has more, the renderer keeps the NEAREST to the eye (centre distance minus the shape's own extent) and the rest is counted in the scene report as `gpu_geo_dropped` plus one stderr line, **never lost silently**. This is the streaming hook for the city (section 7). Not yet done: a frustum cull before the nearest-N pick, per-shape bounding boxes in the shader for early-out (the per-pixel loop is still linear in the shapes sent, so a very dense frame costs more: measure before raising 256), and instancing for repeated cars.
- **Proof (all RAN):** `bv_gpu_geo_test` parity with the CPU ray tests still 0 mismatches and its mutant still fails; new `bv_gpu_geomany_test` (case `geom_many` 7): 200 cylinders each in its own colour, 200 of 200 decode to the right shape (136 beyond the old cap), and the cap-of-64 mutant FAILS with 136 wrong; `geom_gpu` 7, `geom_load` 14, `geom_ray` 20, `base_layers` 14, `particle_gpu` 5, `bv_particles` 47 unchanged. A running editor needs a NEW board session to get the new shader (a session carries its own shader copy).

## 18. THE EDITOR'S PAGE SWITCH BY PLAY (2026-12-14; owner: "u switch it, do it using game play thru"; roadmap A1 BUILT)
- **How:** `title_driver ... --editor <the editor app dir>`: a teleport writes the ledger `PAGE` row first (the authority), rebuilds the page's desk, then calls the editor's OWN Desk action (`@.apps/piececraft-hq/ops/pchq_board_action.sh <bv_session> desk <page>`, the session read from `<editor>/board/state/ui.txt`), which puts `CONFIRM_SET_DESK:<page>` in the editor's command inbox. No `--editor` (every harness case) means nothing outside the app is touched. Case `title_editor` 14 (stub script, control, negative).
- **RAN LIVE on the owner's editor (window 27262979, geometry unchanged before and after), clone c2, relay keys only, no xdotool:** `m` (menu) -> base menu page; 5 left + 2 up to the GARAGE hotspot (hint "GARAGE: press Enter"); Enter -> garage; 8 right + 4 down (hint "CAR LOT (TELEPORT): press Enter"); Enter -> the lot (top bar `page:lot`, `gpu_geo=53 dropped 0`, the clone drawn at its ledger position); 23 right + 15 down; Enter -> buildings (`gpu_geo=32 dropped 0`); a detour round the bank (a straight line is blocked by its footprint, which is the collision working); BACK TO BASE -> `mothra_base`, `gpu_geo=39`, `gpu_part=54`. Pictures in XO dec-14 `7.` and `8.`. Five `PAGE` rows in the live ledger.
- **Honest limits:** the editor's `desk_id` changes a few seconds after the ledger row (the inbox is polled); the clone's walk is driven from a scratch relay file, not yet from the editor's own possession keys (`In: ON` + a game token); the camera does not follow the clone; menus/lots have no return-to-previous-page memory (back goes to the base).
