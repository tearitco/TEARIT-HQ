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
