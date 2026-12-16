# Engine geometry layer: scope, and where we are missing against Godot (2026-12-13)
Owner (2026-12-13): the struts "look bad; don't use voxels, use lines and geometry; voxels are only decoration"; "we can modify engine if we need, basic geom should be possible"; "scope and doc it, it's a must; what else are we missing, we should be competitive with Godot in basic common sense features". Labels: **BUILT** (ran, case or picture) · **READ** (code read today) · **GREP** (a search hit, depth NOT checked) · **MY CALL** (proposal) · **OPEN** · **GODOT** (from my own knowledge of Godot 4, NOT checked today).

## 1. What exists today (the starting line)
| Piece | State | Evidence |
|---|---|---|
| Geometry rows to cells: `base_geometry.pdl` (POLY, LINE, CIRCLE, RING) -> `geom_op` -> BIOME `span` rows -> `rmmc_biome_op` -> the desk | BUILT | commit 51244d988; top-down picture (XO dec-13 `5.*`); cases title_step 11, title_menu 8, room_op 9 pass |
| The 3D engine draws the desk as **cells** (a per-pixel DDA voxel raymarcher, CPU loop or GPU path) | READ | `&.widgits/board-viewer/ops/bv_render_3d.c` (6163 lines), `bv_gpu_raymarch.c` (634) |
| GPU scene primitives: terrain grid, **axis-aligned boxes** (max `BV_GPU_MAX_BOX` 128; wire modes: solid, edges, thin edges, translucent), phymoji models (max 88), tile pictures (32), lights (max 8) | READ | `bv_gpu_raymarch.h` |
| No oriented box, cylinder, capsule, line segment or prism in the engine; a diagonal rail is a staircase of cells in 3D | READ (absence in the header; the CPU path not re-read) | this section |
**Consequence:** every edge in 3D is a grid edge. A diagonal chamfer, a round helipad or a thin rail cannot look right until the engine has real primitives.

## 2. Design: a geometry layer, one authority (answers to the design-choice test, D243)
1. **One authority per fact.** The geometry rows (`geometry.pdl` of a page) are the only source of a shape. The 2D picture, the 3D view and the collision cells are **projections** of them (owner rule 3D must have 2D parity: one scene description, two projections; no second render path).
2. **Row grammar (MY CALL, extends `base_geometry.pdl` which keeps working):** `PRISM | name | z0 | z1 | top | side | x,y x,y ...` (convex polygon, extruded between two heights), `SEG | name | z | radius | top | x1,y1 | x2,y2` (a capsule or round rail), `CYL | name | z0 | z1 | top | side | cx | cy | r`, `BOX | name | z0 | z1 | yaw | top | side | cx | cy | hx | hy`. The four existing rows stay as the 2D shorthand. Units: cells (1 cell = 2 m on the base page), heights in cell-levels, yaw in degrees.
3. **Projection files (derived, safe to delete, rewritten byte for byte):** `geom_op` writes (a) today's BIOME span rows (2D, the cells), (b) `geom3d.txt` (one row per primitive, for the engine), (c) later `geom_cells.txt` for collision. The engine reloads `geom3d.txt` by a marker-size change, like `cells.marker`.
4. **Engine:** a second list beside the boxes, `BvGpuGeo`, limit `BV_GPU_MAX_GEO` 256: analytic ray tests in the shader (ray vs oriented box by slabs, vs cylinder and capsule by the quadratic, vs convex prism by clipping against its half-planes). The voxel grid keeps terrain and decoration (the owner's rule: voxels are decoration). The CPU path gets the same tests so a machine with no GPU sees the same shapes.
5. **Why not the alternatives:** *a mesh importer first* is bigger and needs a texture and normal pipeline the engine does not have; *more rows of tiny boxes* is the voxel look the owner rejected; *drawing geometry only in 2D* breaks parity.
6. **Cost to state in the commit (house rule):** idle cost zero (no new loop); active cost measured with a browser open, one heavy step at a time behind `cpu_gate`; an engine fix reaches a board only through a NEW board session.

## 3. Roadmap (small steps; each has a judge that can fail)
| Step | Size | What you see / what is proven | Judge |
|---|---|---|---|
| G0 freeze the row grammar | S | this section, reviewed by the owner | owner says yes or edits section 2 |
| G1 `geom_op` writes `geom3d.txt` for PRISM / SEG / CYL / BOX | S | deterministic bytes; bad rows refused (concave prism, radius 0, unknown kind) | harness case `geom_op` with refusal controls |
| G2 CPU ray tests for the four primitives | M | hand-computed hit distances for fixed rays; a ray that misses; a ray from inside | case with hand values (written BEFORE the code) |
| G3 GPU shader parity | M | the same scene on CPU and GPU, pixel difference under a stated bound; follows the existing `bv_gpu_*_test` pattern | test op + two opened PNGs |
| G4 the base page on real geometry | S | the octagon deck with true chamfers, round pad, thin rails, a boom that is a line | before/after photos of the live board |
| G5 collision from the same rows | M | walking is blocked by the rails and the sea edge computed from `geom_cells.txt` (today `title_step` reads the cells) | case `title_step` rows for the rail; one negative control |
| G6 docs and the editor | S | compendium entry (what a person must SEE); a row-per-shape inspector later | owner photo check |
**Order:** G0 to G1 first (no engine risk), then G2 to G3, then G4 to G5. **Risks:** the box and model lists share a uniform budget (a bigger scene can fail to compile on weak GPUs: measure first); convex only (a concave shape is split into convex pieces by `geom_op`, which is its own small job); heat (the machine reached 94 C earlier; engine work runs behind `cpu_gate` with `--stop-engines`).
**Not decided (owner):** whether `PRISM` may be concave in v1; whether round bridges and pipes (SEG with radius) are wanted on the first pass.

## 4. What else are we missing: a Godot comparison for basic features
Godot's column is from my knowledge of Godot 4. The house column is what a search found: **GREP means a file matched, not that the feature works**. Treat each GREP row as "ask the owner of that area". Priority is mine.
| Area | Godot has | House today | Gap and priority |
|---|---|---|---|
| Real 3D shapes (box, cylinder, capsule, prism, CSG, meshes) | MeshInstance3D, CSG nodes, glTF import | cells and boxes only | **P0: this document (G0 to G6).** Mesh import (glTF or OBJ) is P2 and can reuse the primitives |
| Collision shapes and bodies | CollisionShape3D, CharacterBody, Area3D | ad hoc blocked-cell tests per app (`title_step`, others GREP) | **P1:** one shared collision op fed by the geometry rows (G5), not a copy per app |
| Pathfinding / navigation | NavigationRegion, NavigationAgent | GREP hits in `cdda-hq`, `rpg-space`, `tearit-map`, `rpg-pvp-hq`, i.e. several per-app copies, no shared op found | **P1:** dedupe into one `nav_op` with a case (a "paradigm to reuse" check first) |
| Animation | AnimationPlayer, Tween, state machines | only a lerp-style hit in unrelated ops; no clip or keyframe rows found | **P1:** `anim_op` with KEY rows (time, value, ease), driven by the ledger clock; the cutscene player needs it |
| Lights and shadows | directional, omni, spot, shadow maps | up to 8 lights (READ); shadow rays are a v3 TODO in the GPU header (READ) | **P1:** check what the CPU path does; ground shadows are the cheap first step |
| Particles and effects | GPUParticles3D | nothing found (the only hit was `stb_image.h`) | P2: a small emitter op (rows: rate, life, speed, tile) |
| Audio buses, 3D sound | AudioServer, AudioStreamPlayer3D | many sound files (GREP): the narration and effect tools exist; no mixer or positional sound seen | P2 |
| UI | Control nodes, themes, containers | khtpm windows and nav-numbered menus (READ, strong and unusual) | P3: no gap in kind; a "layout-only page" is now data (title page) |
| Tile and grid maps | TileMap, GridMap | the desk cells and `rmmc_biome_op` (BUILT) | no gap in kind |
| Input map and remapping | InputMap actions | per-app `keys.pdl` KEYVERB rows (READ in the plan) | P3: one shared action map |
| Undo / redo in the editor | EditorUndoRedo everywhere | a GREP hit in `tomom_manager` only; editor undo not found | **P1:** an editor edit is a row, so undo is "append the inverse row": design it with the ledger |
| Inspector and scene tree | Inspector, Scene dock | blueprintz book/page/event editor (memory: the book tool) | P2: a per-primitive inspector after G6 |
| Signals / events | signals, groups | event pages and verbs (BUILT, a real strength) | no gap in kind |
| Hot reload, debugger, profiler | live reload, remote tree, profiler, monitors | no frame-time overlay found; `cpu_gate` and `cpu_guard` exist | **P1:** a frame-ms overlay in the engine (cheap, makes every perf claim measurable) |
| Export / packaging | export templates | `pack_op` (BUILT, `verify` plus an unzip smoke test in the plan) | P3 |
| Localization | translation tables, TranslationServer | EN/JA narration and subtitles exist; no string table found | P2: a `STR` row table per app |
| Save / replay | resources, scenes | **the ledger: replay, hash chain, refused edits (BUILT)** | **our strength: Godot has no equivalent of deterministic replay out of the box** |
| Networking | high-level multiplayer API | `palnet_peer` is 127.0.0.1-only; the web chain is separate (memory) | P2 |
| In-house AI | none built in | hai, concept bank, FSM/GOAP plan | our own lane |

## 5. Reading the table
- **Competitive does not mean cloning.** The house wins on determinism (ledger and replay), data-driven rules (every rule an op behind an event page) and the harness that can fail. It loses on the visible basics: shapes, shadows, animation, collision and an undo that the owner can trust. Those are the P0 and P1 rows.
- **Suggested order after G6:** `anim_op` and the frame-ms overlay (both small, both unblock others), then the shared `nav_op`, then editor undo as inverse rows, then ground shadows.
- **Not verified today:** every GREP cell, every "found none" (a search can miss a differently named file), and the Godot column. Each should be checked by whoever picks the row up, and the cell corrected in this file.

## 6. Decisions I need from you
1. Approve the row grammar in section 2 (or edit it): `PRISM`, `SEG`, `CYL`, `BOX`.
2. Convex only in v1 (recommended) or concave from the start.
3. Start with G0 and G1 now (no engine risk), engine work G2 and G3 as the next sprint (recommended).
4. Is the Godot comparison list the right yardstick, or do you want a different engine as the reference?

## 7. Status 2026-12-13 (later) and the comparison with Godot's source
Owner: "godot/unreal is good as long as you use their code to compare; grammar etc is fine, use house shape and precedent, your call, hybrid and flexible. Go." Decision (mine): **the row grammar of section 2 is approved as written; convex-only in v1; engine work follows now.**
**BUILT (G1):** `geom_op` writes the 2D cells and `geom3d.txt` for PRISM, SEG, CYL, BOX; case `geom_op` 23 pass (hand values, determinism, five refusals, no partial file); commit e79332fd8. The case caught two real bugs (a prism read its side tile as the point list; a box at yaw 90 lost edge cells to `cos(90)` = 6e-17).
**BUILT (G2, CPU only):** `&.widgits/board-viewer/ops/bv_geom_ray.inc` (pure, text-included) with box, prism, upright cylinder and capsule ray tests; test op `bv_geom_ray_test.c`; case `geom_ray` 20 pass: hand values (a unit box from the left t=4, a cylinder cap t=2, a capsule end cap t=4.5, a triangle prism hypotenuse t=3), refusal-style misses, **20000 seeded rays per shape against an independent sampling oracle with 0 mismatches** (about 23000 entries and 800 inside-starts), and a **mutant** (prism entry test flipped) that the oracle catches. NOT yet read by the renderer: G3 and G4 remain.
**Compared with Godot (MIT, `core/math/geometry_3d.h` and `aabb.cpp`, read 2026-12-13 by a fetch agent; the epsilon values live in headers it did not read):**
| Topic | Godot | Ours | Why |
|---|---|---|---|
| Ray starts inside a solid | inconsistent: cylinder and AABB return a hit (the cylinder with a meaningless normal), convex planes and sphere return a miss | **one rule: hit at t=0, `inside=1`, zero normal** | the renderer must not draw a solid the camera is inside, and must know it; Godot's AABB has an `r_inside` flag, the others do not |
| Capsule | no direct ray test (only `build_capsule_planes`, a polygon approximation, in a file not read) | **exact: finite cylinder body + two sphere caps** | rails and pipes are capsules; a polygon approximation would show facets |
| Box | slab method, no epsilon, parallel only when the direction component is exactly 0 | a box is a 4-corner prism clipped by Cyrus-Beck; parallel when `|n.d| < 1e-12` | one clip routine instead of two, and boxes can turn about the vertical axis |
| Convex solid | Cyrus-Beck against plane arrays, outward normals, a start outside a parallel plane is a miss | the same method, the planes built from the polygon edges and the two heights | matches the plan to feed the shader the same planes |
| Cylinder | solid, capped, centred on the world origin, axis chosen by an argument, 2D slab clip | upright, any centre, xz quadratic intersected with the y slab | our shapes sit anywhere on a page |
| Returns | bool plus entry point and normal, no distance | a hit record: `t`, `inside`, normal | the shader and the collision code both need `t` |
**Unreal** is source-available under a licence that does not allow copying its code into other engines; I did not read it. Its public documentation is a fair source for feature names (collision channels, navigation, Niagara, Sequencer) when we compare features in section 4, but not for code.
**Next:** G3 (the same four tests in the GPU shader, parity against the CPU path with a stated pixel bound), then G4 (the base page rails, deck chamfers, round pad and crane boom drawn from `geom3d.txt`), then G5 (collision from the same rows). G3 touches `bv_gpu_raymarch.c` and `bv_render_3d.c` (shared, 6000 lines): engine work behind `cpu_gate --stop-engines`, and the fix reaches a board only through a new board session.

## 8. Status 2026-12-13 (evening): G3 to G5 done, plus layers, motion and the live tick

Operating guide with commands, costs and traps: `TITLE-SCREEN-LAYERS-MOTION-LIVE-DRIVER-AND-MISSIONS-HOW-TO-2026-12-13.md`. Decision log D244.

- **G3 (GPU shapes): DONE.** Prism, cylinder and capsule tests in `bv_raymarch.frag`; case `geom_gpu` 7 of 7 (0 mismatches over 76,800 pixels, a mutant caught). The cap is now **64** shapes (it was 32: the 33rd shape of the base was dropped silently; `scene_report.txt` `gpu_geo` against `gpu_geo_cap` shows it).
- **G4 (the engine loads a desk's `geom3d.txt`): DONE.** `bv_geom_load.inc`, case `geom_load` 14 of 14.
- **G5 (collision and the 2D picture from the geometry rows, Option A): DONE for walking and the picture.** `geom_op` writes `geom_cells.txt`; **the taller of the terrain glyph and the shape height decides** (a plain override would erase the buildings from the deck and make them walkable). `title_step` reads it (drafted by a free worker, read line by line); cases `geom_op` 35, `title_step` 17.
- **Layers: DONE.** One file per layer, `LAYER` rows in `base_layers.pdl`, op `layers_op`, case `base_layers` 14. Voxel layers are OFF for the base until the owner is happy with the geometry.
- **Motion: DONE for 3D.** `SPIN | name | pivot x | pivot y | deg/s`, pure `bvg_spin`, the rotor turns once a second. Collision and the 2D picture stay at the rest pose.
- **Live frames: DONE.** A desk with a `SPIN` shape makes the engine draw by itself at `live_fps` (default 10); measured about 27% of a core in all (engine 18.1%) on the editor, none for a desk without motion.
- **Still open:** the CPU render loop draws no shapes; legs under the deck; weak-GPU uniform budget unmeasured; a `BOX` with a pitch/roll; shape-vs-shape collision; the web copy (`MOTHRA-BASE-WEB-VERSION-...`, design only).
