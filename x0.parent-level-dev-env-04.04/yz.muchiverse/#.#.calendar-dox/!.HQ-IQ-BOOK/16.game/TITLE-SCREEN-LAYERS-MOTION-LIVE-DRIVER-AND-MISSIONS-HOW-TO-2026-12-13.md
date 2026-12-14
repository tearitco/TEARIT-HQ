# The title screen (Mothra Base): layers, motion, the live tick, the key driver and the fake mission (how to, 2026-12-13)

What is BUILT, how to run it, what it costs, the traps, and what is NOT built. Every number below was observed on 2026-12-13 (claude). Companion docs: `ENGINE-GEOMETRY-LAYER-SCOPE-AND-GODOT-GAP-2026-12-13.md` (the geometry layer), `08-roadmap/RESPONSE-PLAN-MOTHRA-BASE-0000-CLONES-HELICOPTER-AND-TOWN-SPRINT-2026-12-13.md` (the sprint), `MOTHRA-BASE-WEB-VERSION-ON-GITHUB-PAGES-...-DESIGN-2026-12-13.md` (the web copy, DESIGN ONLY).

## 1. The files (all in `44.xyz.01.00/@.apps/0_the_title_screen/`)

| File | Kind | What it is |
|---|---|---|
| `base_layers.pdl` | CONFIG | `LAYER \| name \| on or off \| biome or geometry \| file`. Which layers are built. Today: terrain on, structure on, vehicles on, **voxel_buildings off, hotspot_markers off** (owner: see all the geometry before voxels). |
| `base_biomes.pdl` | CONFIG (layer terrain) | tiles and the sea (voxel columns) |
| `base_layer_buildings.pdl`, `base_layer_markers.pdl` | CONFIG (voxel layers) | tower, hangar, office, silos, crane base, containers; the six hotspot marker blocks |
| `base_geometry.pdl` | CONFIG (layer structure) | deck, four bridges, rails, helipad, crane boom, pipes as **true shapes** (`PRISM`, `SEG`, `CYL`, `BOX`) |
| `base_vehicles.pdl` | CONFIG (layer vehicles) | the helicopter and the truck from the blueprint, and the **`SPIN`** rows that turn the rotor |
| `missions.pdl`, `keys.pdl` | CONFIG | the fake mission `m_test`; which key does what |
| `ops/layers_op.c` | op | merges the enabled layers into one biome file and one geometry file |
| `ops/geom_op.c` | op | geometry rows to `geom3d.txt` (3D primitives, `SPIN` rows), `geom_cells.txt` (collision and 2D picture), and BIOME rows for cell shorthand |
| `ops/title_step.c` | op | the **walking rule** (pure): map glyph, `geom_cells.txt` (the TALLER wins), `blocked_glyphs.txt`, hotspots |
| `ops/title_op.c` | op | the **ledger** (`state/clones.ledger`, hash chained): clones, `POS`, missions, tears |
| `ops/title_driver.c` | op | the **key driver**: relay key to the ops above |
| desk `0_the_title_screen-pchq/pieces/system/maps/0_the_title_screen/mothra_base/` | PROJECTIONS | `cells.txt`, `map.txt`, `geom3d.txt`, `geom_cells.txt`, `events.txt` (the clone's row)... all derived; `state.pdl` lists each |

## 2. Rebuild the desk after editing a layer or a shape

From the app folder (binaries in `ops/+x/`; build with `gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/<op>.+x ops/<op>.c -lm`):

```
./ops/+x/layers_op.+x base_layers.pdl base_biomes.merged.pdl base_geometry.merged.pdl
./ops/+x/geom_op.+x base_geometry.merged.pdl base_biomes_geom.pdl <desk>/geom3d.txt base_biomes.merged.pdl <desk>/geom_cells.txt
rmmc_biome_op base_biomes.merged.pdl <desk>          # paints cells.txt, map.txt, ...; `png <desk> out.png 10` is the top-down picture
rm base_biomes.merged.pdl base_geometry.merged.pdl
```

`rmmc_biome_op` has no installed binary: build it from `@.apps/rmmc/ops/rmmc_biome_op.c` with `-lpng -lz -lm` into a scratch folder. **To toggle a layer:** change `on`/`off` in `base_layers.pdl`, rebuild as above, then **start a NEW board session** (the live editor reads the desk when its session starts).

## 3. Shapes and motion (rows)

- `PRISM | name | z0 | z1 | top | side | x,y x,y ...` convex; `SEG | name | z | radius | top | p1 | p2` (a rail or axle, endpoints may be decimals); `CYL | name | z0 | z1 | top | side | cx | cy | r`; `BOX | name | z0 | z1 | yaw | top | side | cx | cy | hx | hy`. A cell (x,y) spans x..x+1; a centre `cx` is the middle of its cell.
- **`SPIN | name | pivot x | pivot y | degrees per second`** turns the named shape about the pivot (cell index, +0.5). The helicopter rotor: 360 deg/s (1 revolution a second) about the mast (104,74). Only the **3D view** moves; collision and the 2D picture stay at the rest pose. The math is `bvg_spin` in `&.widgits/board-viewer/ops/bv_geom_load.inc` (pure in `t`).
- The GPU holds **64 shapes** (`BV_GPU_MAX_GEO`; header and shader arrays must match). The base has 33. `scene_report.txt` says `gpu_geo`, `gpu_geo_loaded`, `gpu_geo_cap`: **read it after every change** (the 33rd shape was dropped silently at cap 32 until it showed).

## 4. The live tick (frames by themselves)

Before 2026-12-13 the 3D daemon drew only when a window asked (`.gpu_render_req` grew): **0 new frames in 6 s** with nobody touching the window. Now, when the shown desk has a `SPIN` shape, the daemon asks itself for a frame every `1000/live_fps` ms (`arrow_config.txt` key `live_fps`, default 10, 0 = off; the load governor's minimum gap still applies). A desk with no motion costs what it did.

**Measured cost** (20 s, the editor open on the base, nobody touching it, no browser): engine **18.1%** of a core, window 3.9%, projector 4.6% (about 27% in all), 39.8 C, load 2.46. Not measured with a browser open; `live_fps` 5 would roughly halve it. Frames confirmed by `dump_frame_png_op`: 4 distinct frames in 6 samples 0.3 s apart.

## 5. The key driver and the fake mission

`ops/title_driver.c`: `title_driver <app_dir> <relay_file> [--desk D] [--keys K] [--once] [--from-start] [--owner-pid N]`. The relay lines are `<key> <ms>` (arrows 1000 to 1003, WASD, Enter 13, space 32, E 101; codes in `keys.pdl`). Per key: `title_op where` (the ACTIVE clone and its ledger position) -> `title_step` decides the move -> `title_op place` writes a `POS` row -> Enter beside a hotspot runs `title_op act`. **The driver writes no fact itself.** Projections it rewrites (only when their bytes change): `state/driver_feed.txt` and the desk `events.txt` row that draws the clone.

**The fake mission `m_test`** (`missions.pdl`): stand beside the OFFICER BRIEFING desk (92,84) and press Enter to take it; stand beside the HELIPAD (106,71) and press Enter to finish it: **+2 tears**. A second Enter gives nothing. Rows: `MISSION_START | m_test | c1`, `MISSION_DONE | m_test | c1`, `GRANT | tears | 2`. A mission is data; the ledger is the authority.

**Harness (all pass on 2026-12-13):** `title_driver` 23, `title_op` 23, `title_step` 17, `title_menu` 8, `room_op` 9, `geom_op` 35, `geom_load` 14, `geom_ray` 20, `geom_gpu` 7, `base_layers` 14. Hand values for the driver case: spawn (96,85); 3 left + 1 up = (93,84), 5 `POS` rows; blocked key = no row; tears 3 - 1 + 2 = 4; a damaged `events.txt` is rewritten from the ledger; a tampered ledger exits 3.

**Start it for real** (NOT done on the live editor): `title_driver <app> <relay> --owner-pid <editor pid>`; the relay path is `bv_h1=` in `@.apps/rpg-edit-hq/board/state/ui.txt` (the session's `interact_relay.txt`). Register the process with `proc_reg_op` / `kh_spawn.sh` when started for real (house rule); it exits with its owner. Test first with a scratch relay and `--once`.

## 6. Traps found today (each cost time)

1. **A board session carries its own copy of the shader and the engine binary.** Installing a new `bv_render_3d.+x` or `bv_raymarch.frag` does nothing for an open window: restart the board (`sh @.apps/rpg-edit-hq/button.sh run` after ending the window, projector, daemon and engine **by exact pid**). `cmp` the engine's `/proc/<pid>/exe` with the installed binary.
2. **Screen grabs are black on this Wayland desktop** (`ffmpeg x11grab` gives an all-black PNG; identical grabs prove nothing). The valid picture of a window is `dump_frame_png_op <window id> <png>`; of a scene, `scene_shot.sh` on a COPY of the session.
3. **The HUD prints the engine's pid.** Two renders of the same scene differ in that text. Compare a **crop** of the area, and always run a **control** (two renders with the old binary must be identical).
4. **Timing aliasing:** a rotor at 1 rev/s sampled once a second looks still. Sample at 0.3 s.
5. **`scene_shot.sh` `edit:` refuses a target behind a symlink** (the maps folder). Do not rely on it for the desk; use a different control.
6. **The harness case format uses `|` as the separator.** A `|` inside a `sed` argument or a search text breaks the row: write it as `\p`. A control that "passes" because its setup silently failed is the classic trap: break the setup on purpose once.
7. **`title_step` row cap (FIXED 2026-12-13):** it was 40, then 128; the 160-row base still answered "outside the map" for every cell at row 128 and below. It is 256 now (the page maximum), with case rows at row 140 (legal) and 159 (the edge, BLOCKED). A page may not exceed 256 rows.
8. **The layer toggle is data; a stale desk is not.** After toggling, the desk files must be regenerated and a new session started, or the old picture stays.
9. **A relay half-line** is possible: the driver waits for the newline.

## 7. Not built / not verified

- The driver is **not running** on the live editor (needs the relay path and the owner's go), and the **camera does not follow the clone**.
- `events.txt` `dir` (0 up 1 right 2 down 3 left) is a **guess** about the engine's meaning.
- `POS` rows grow about 50 bytes a step: **no cap yet** (the runtime-file rule asks for one; a `compact` verb or rotation is the fix).
- The truck does not move; the helicopter only spins (no tail rotor, no hover, no landing).
- Collision and the 2D picture ignore `SPIN`. The CPU render path draws no shapes. Legs under the deck are not drawn.
- Weak GPUs: the 64-shape uniform budget is measured only on this machine's GPU.
- A **free worker** drafted the walking-rule change (`title_step`, opencode/subq-savant); `title_driver`, the `title_op` extension and `layers_op` were written by hand (the `doc` worker job failed on all 9 models).
- The web copy: `MOTHRA-BASE-WEB-VERSION-ON-GITHUB-PAGES-...-DESIGN-2026-12-13.md`, design only.
