# Where we are and the road to Car City (status and roadmap, 2026-12-14, claude)

Labels: **BUILT** (RAN, a case or a look) · **PARTLY** · **NOT BUILT** · **DESIGN** (my recommendation) · **SAID** (the owner). Every number was observed on 2026-12-13 or 14. Companion docs: `RESPONSE-PLAN-MOTHRA-BASE-0000-CLONES-HELICOPTER-AND-TOWN-SPRINT-2026-12-13.md` (the sprint M0 to M9, sections 15 and 16), `16.game/TITLE-SCREEN-LAYERS-MOTION-LIVE-DRIVER-AND-MISSIONS-HOW-TO-2026-12-13.md` (how to run all of it), `16.game/ENGINE-GEOMETRY-LAYER-SCOPE-AND-GODOT-GAP-2026-12-13.md`, `16.game/MOTHRA-BASE-WEB-VERSION-...-DESIGN-2026-12-13.md`.

**"Car City" means** (READ, plan section 4): **M8 Garage level + vehicles** (heli to the garage, drive a car, call the heli back) and **M9 Town, Centon-style** (dealership, airport, roads, cars driven by entities, traffic as FSM, a generator `city_gen_op`, decision D145).

## 1. Where we are

| Area | State | Evidence |
|---|---|---|
| Start screen, clones, tears | **BUILT** | `title_op` ledger (hash chained), `title_menu`; cases `title_op` 23, `title_menu` 8 |
| Mothra Base page, true geometry (deck, bridges, rails with gaps, round pad, crane, pipes), rescaled to the blueprint, 192 x 160 page | **BUILT** | engine layer G0 to G5 (D243); cases `geom_op` 35, `geom_ray` 20, `geom_gpu` 7, `geom_load` 14; offline 3D renders looked at |
| Layers as files, toggled in a `.pdl` (voxel layers OFF for now) | **BUILT** | `layers_op`, case `base_layers` 14 |
| Vehicles as geometry: helicopter (rotor **turns**), truck | **BUILT** | `SPIN` rows, `bvg_spin`; frames changing on the live window |
| Live frames: the engine draws by itself when a shape moves | **BUILT** | `live_fps` 10: about 27% of a core measured (engine 18.1%, window 3.9%, projector 4.6%), 39.8 C |
| Walking rule that reads the shapes (taller of terrain and shape wins) | **BUILT** | `title_step`, case 17 |
| Key driver (relay key to ledger rows) | **BUILT, not running live** | `title_driver`, case `title_driver` 23 |
| Missions as data; fake `m_test`; **mission 1** `m_cars` (go to the garage, recover a car, +3 tears) | **BUILT** | case `title_cars` 28 |
| **Garage and traffic as SEPARATE PAGES teleported to**; traffic is a stub | **BUILT (pages), traffic EMPTY** | `rooms.pdl`, `garage_geometry.pdl`; teleport by a `PAGE` ledger row |
| Vehicle stats page (by type, at the base) and menu pages (base, vehicles, missions) as pages under the book | **BUILT** | pages rebuilt from the ledger on arrival |
| Web copy (offline), published | **BUILT, LIVE** | `https://jbmblockroachezinc.github.io/mothra-base/`; case `web_mothra` 28: the C driver and `game.js` give byte-identical ledgers |
| Docs, XO copies, decisions D243 to D246 | **BUILT** | book `16.game`, XO `32.Dec/dec-13` |

## 2. What is NOT built (the honest list)

1. **The editor does not show the new pages.** The driver changes the clone's `PAGE` row and rebuilds the desk, but nothing calls the editor's page switch (`pchq_board_action.sh <session> desk <id>`, plan 13(c)); the live editor has not been given a session with the garage or menu desks.
2. **The driver is not started on the live editor**, and **the camera does not follow the clone.**
3. **No driving.** A car is a model and a row; nothing moves a vehicle, nothing enters or exits one, the helicopter does not fly or arrive (no cutscene wired).
4. **`POS` rows have no cap** (about 50 bytes a step, no compaction).
5. **Render limits:** the GPU holds **64 shapes**; the CPU render path draws no shapes; no spatial culling; legs under the deck are not drawn.
6. **No traffic, no city, no `city_gen_op`, no dealership, no airport.**
7. **Web:** no chain or wallet (design only), no Centroid page, no touch controls.
8. **Workers:** one free-worker job accepted and installed (`title_step`), one accepted and **not installed** (`hot_check`, the hotspot list check), one failed on all 9 models (`doc`).

## 3. The road to Car City (my call, in order; each step has a proof that can fail)

**Phase A: make what exists play live (small steps, owner's windows involved, so each asks first).**
- **A1. `transfer_op` + the editor page switch.** First measure `pchq_board_action.sh desk` in a SCRATCH editor (its side effects are unmeasured), then the op: a `PAGE` row plus the switch call. Proof: the one-page invariant over a replayed ledger; a photo of the garage on the live board.
- **A2. Start `title_driver` on the live editor** (owner's go; registered with `proc_reg_op`, ends with its owner), film the walk with real relay keys; **camera follows the clone.** Proof: a PNG pair (before/after a key), the ledger row.
- **A3. `POS` cap:** a `compact` verb that folds old `POS` rows (ledger stays verifiable) or rotation by segment. Proof: replay equals before and after; a tampered fold is refused.
- **A4. The helicopter arrives and the tablet is the menu:** a cutscene on the existing `cut_op` (arrive, land on the pad), mission list = `menu_missions`. Proof: `CUT_START`/`CUT_SEEN` rows, a film.

**Phase B: Garage level and vehicles (M8).**
- **B1. Enter / exit a vehicle:** rows `ENTER | clone | vehicle` and `EXIT`, one rule op, invariant: a clone is in at most one vehicle, a vehicle at most one driver.
- **B2. Driving, real time without a row per frame (DESIGN, the key idea):** a drive is a **trip**, not a stream of positions. The ledger holds `DRIVE_START | vehicle | from | seed | t0` and `DRIVE_STOP | vehicle | t1 | at`; the position in between is **derived** by a pure op from the start, the inputs sampled into compact segments, and the clock (the same idea as the +fx rate model: a derived series, no state file). Proof: replay gives the same position; two machines agree.
- **B3. Vehicle collision against the geometry cells** (the cells already exist: `geom_cells.txt`). Proof: a car cannot enter a taller cell; a control with the cell removed passes.
- **B4. Heli recall** (a row and a cutscene). **B5.** the garage on the live board (needs a NEW board session).

**Phase C: Traffic (the traffic page).**
- **C1. `traffic_op`:** roads as a grid of segments (data), lights as a small FSM, cars as entities that follow a segment graph; derived positions from `seed + t` (no state file). Proof: a seeded run of N cars for T ticks gives **zero collisions**; a deliberately stuck light **fails** the run (the plan's own proof).
- **C2. The traffic page shows it** (the live tick already draws moving shapes).

**Phase D: Car City (M9).**
- **D1. Decide the render path (see section 4).**
- **D2. `city_gen_op` (D145):** a seeded generator that writes a **projection** (roads, blocks, buildings, parks) into a NEW page; the ledger holds only what players did. Proof: the same seed gives the same bytes; a different seed differs.
- **D3. Dealership and airport** as hotspots on the city page (buy a car for tears; fly out); **D4. entities drive** (the traffic FSM from C1 on the generated roads); **D5.** the city page is teleported to from the base like the garage.

**Phase E: in parallel, never blocking:** the **web copy** follows each phase (a JS port per rule op, a parity case like `web_mothra` for each), then the **chain page** (online mode, tokens) from the web design doc.

## 4. The decision that shapes the city (owner)

A city needs **hundreds to thousands of surfaces**; the GPU holds **64 shapes** (a uniform budget; a weak GPU is unmeasured). Options:
1. **Hybrid (recommended).** Roads, buildings and parks are **voxel columns** (cheap, the engine's strength, and the voxel layer already exists and is switched OFF); **vehicles and props are true shapes**, only the ones near the camera (a per-chunk cull keeps it under the cap). The geometry-first rule you set stays true for what moves and what is detailed.
2. **Raise the shape budget** by packing shapes into a texture or buffer instead of uniforms (an engine change, needs a measurement on weak GPUs, then every consumer benefits).
3. **Geometry for everything** and a chunked, culled renderer (the Godot way). Largest engine work; deferred.

Other decisions I need: **(a)** is a car driven by keys continuously (the trip model in B2) or cell by cell like walking; **(b)** how real the traffic must be (lights and lanes, or simple following); **(c)** the `POS` cap rule (A3); **(d)** may I start the driver on the live editor and run a NEW board session (A1, A2, B5).

## 5. Risks

- **CPU:** the live tick is about 27% of a core for one spinning rotor; a city with many moving cars multiplies draw work. Budget per phase, measure with a browser open, stop at a guard kill (AGENTS.md).
- **Ledger growth** (A3) and **two copies of every rule** (C and JS): the parity cases are the defence, keep adding one per rule.
- **The page switch** may have side effects on the owner's window (In mode, reload key): first in a scratch editor.
- **Franchise names** stay out of anything published (the blueprint is a size reference only).

## 6. Offloading (house rule)

Bounded drafts go to the free workers through `oc_job_op` **one at a time** with a validated judge: candidates are `hot_check` install, the `traffic_op` road-grid tables, the `compact` verb, the JS ports of `traffic_op` and `city_gen_op` against their C twins. Judged by a script, every line read, the owner informed at 25/50/75/100. Engine, renderer and the page switch stay with me.

## 7. Next three steps if you say go

1. **A1:** measure the editor's page switch in a scratch editor, then `transfer_op` (nothing on your window).
2. **A2:** with your OK, the driver on the live editor and a film (a short restart of the editor).
3. **B1/B2:** enter and exit, then the trip model with its replay proof.

## 8. Update 2026-12-14 (later): owner chose HYBRID; added scope

Hybrid city confirmed. Added by the owner: the engine must scale with GTA / Minecraft tricks (chunks, streaming, culling, LOD, instancing, derived traffic), loading a clone with several clone files shows a choose page (BUILT, `title_cars` 36, `web_mothra` 28), traffic, car damage and cops with a wanted level. Design: `16.game/ENGINE-SCALE-GTA-MINECRAFT-TRICKS-TRAFFIC-CAR-DAMAGE-AND-WANTED-DESIGN-2026-12-14.md`. Phase C/D gain a **benchmark harness first**; new phases F (damage) and G (wanted and cops) follow driving.

**UPDATE 2026-12-14 evening: A1 is BUILT.** The title driver takes `--editor <editor app dir>` and the live editor follows every teleport (garage -> car lot -> buildings -> base were played on the owner's real editor, pictures in XO dec-14 `7.`, `8.`; case `title_editor` 14). The engine also lost its 64-shape page cap the same day (data texture, 256 per frame, 4096 per page, `gpu_geo_dropped` reported; case `geom_many`). Design doc sections 17 and 18 of `16.game/ENGINE-SCALE-...-2026-12-14.md`.
