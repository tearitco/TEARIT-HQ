# Board 2D and 3D view: checklist and template for a new desk (2026-12-01)

Labels: **READ** = read in the code or a file. **RAN** = run on debil scratch (`~/doom-hangar-proof`, display :11) and the photo was opened. **OPEN** = not proven, or not fixed.

Case that produced this: the Doom hangar (`@.apps/doom`, desk `e1m1_hangar`, piece app `@.apps/piececraft-hq`) showed an empty blue plane in 2D while 3D drew everything.

---

## 0. Cause and fix (one page)

**Cause 1: the 2D desk slice sits at `current_z`, and the Doom desk had no tiles there.** (READ)
- `&.widgits/board-viewer/ops/bv_render_2d.c`, `p2d_atlas_main()` (before the fix, lines ~1490-1520): a flat cells desk (`cells.txt` + `cells.rgba`) draws ONE z-slice, `cur_z` from `pieces/system/bv_state.txt`.
- A cell with glyph height E has top `floor_z + E`. The slice shows that cell's tile only when `cur_z == top` (or inside rock under the top). Any other `cur_z` gives `t = 0`, which paints the blue fill (`90,150,210`).
- Doom: `floor_z=16` (`board_manifest.txt`, the same on every pc-hq board), so the walls and floor top at 17.
- `current_z` is mirrored from the xelector's `pos_z` on z/x (`bv_menu_input.c` ~1336). New Game sets the xelector `pos_z=0` (RAN: `pos_x=9 pos_y=66 pos_z=0` straight after New Game). So `current_z=0`, the slice is empty, the frame is blue (RAN, control photo).
- Working desks have the xelector at the surface: rpg-space, teario-make, rpg-dust, civ-rpgce, rpg-edit-hq all have `pos_z=17` (READ).

**Cause 2: events rows were never drawn on a cells desk.** (READ)
- `draw_map_events()` (rows `x y r g b name index dir pattern`) is called only in the `map.png` branch (~line 1811). The cells path never called it, so `rig:asa`, `rig:imp1`, `pool`, `tracer` rows were invisible in 2D.

**Fix (shared renderer, no Doom code)**
1. `p2d_atlas_main()` runs two passes. Pass 0 draws the slice at `cur_z`. If pass 0 draws no tile, pass 1 draws the surface slice `floor_z+1`. This is the same rule as the 3D default (`bv_render_3d.c` `default_current_z()` comment, ~1976-1986: "an empty Z-slice reads exactly like a broken/blank view"). Desks whose xelector is at the surface are unchanged.
2. `p2d_events_flat()` runs after the tiles. A row whose charset sheet exists (`#.NNEST_ASSETS/tsots-characters/<name>.png`, looked up as `draw_map_events()` does) is left as before. A row with no sheet is drawn as one solid square in the row's own `r g b`, inset by 1/6 of the cell.

Files: `&.widgits/board-viewer/ops/bv_render_2d.c` (only file changed).

Cost (READ from the code, not measured as CPU): the second pass runs only when the first draws nothing. Events are read once per frame (one small file), with at most 16 `stat` calls per sheet-less row. Runs per change tick, not per tick of the 3D engine.

---

## 1. (a) The rule the code enforces for a flat 2D desk (READ)

**Which picture is drawn** (`main()` in `bv_render_2d.c`):
1. `render_mode` must be `0` (or `2` for the side slice). `render_mode` absent means 3D (dispatch default 1). RAN: a fresh session starts in 3D on the title page.
2. `desk_map_png()` finds `<book>/<desk>/map.png`. If it exists and loads, it is blitted (`map_ok=1`), with events and pieces drawn over it.
3. Else `p2d_atlas_main()` draws `cells.txt` + `cells.rgba` (`map_ok=2`).
4. Else the glyph grid (`bv_state` `view_2d_style` = `ascii`/`emoji`/`scene`/`color` skip the atlas path).

**Files the atlas path reads** (all under the focused piece app root, e.g. `@.apps/piececraft-hq/`):

| File | What it gives | Who writes it |
|---|---|---|
| `pieces/system/bv_state.txt` | `render_mode`, `view_2d_style`, `current_z`, `selector_x/y`, `focused_project_root` | the board window (`bv_menu_input`) |
| `pieces/world_01/state.txt` | `desk_id`, `map_id` (the desk to draw) | `doom_event.sh` / the book |
| `pieces/system/board_manifest.txt` | `floor_z`, `z_base`, `z_count` | the chunk generator (`floor_z=16` everywhere) |
| `pieces/xelector_01/state.txt` | `pos_x`, `pos_y`, `pos_z` (drives `current_z` on z/x) | `bv_menu_input` and the game |
| `<book>/<desk>/cells.txt` | `width=`, `height=`, `tile_px=`, `atlas_cols=`, then `cells` and rows `F,W,D` per cell | the desk author |
| `<book>/<desk>/cells.rgba` | the tile strip: `atlas_cols*tile_px` wide, RGBA8, any height | the desk author |
| `<book>/<desk>/map.txt` | one glyph per cell; the glyph picks the extrude height | the desk author |
| `<book>/<desk>/extrusion.pdl` | `EXTRUDE | a|b|c | n` (the code reads only the letters `a`, `b`, `c`) | the desk author |
| `<book>/<desk>/events.txt` | rows `x y r g b name index dir pattern` | `hangar_events_op` (Doom) |
| `<book>/<desk>/cells.marker` | size grows on change: reload trigger | the desk writer |
| `pieces/display/view_2d_cam.txt` | the 2D camera (written by the renderer) | the renderer |

Shape check (READ, `p2d_atlas_main`): `cells.rgba` size must be a whole number of rows of `atlas_cols*tile_px` pixels. Doom: 9216 bytes = 96 px x 24 px (4 tiles of 24 px) (RAN, measured with `od`).

**Slice rule**: cell at glyph height E, top = `floor_z + E`. `cur_z > top` gives air, `cur_z == top` gives the surface tile (walls use `wallv`), `cur_z >= top - dep` gives rock, below that air (READ).

**Default of `current_z`**: absent means `floor_z+1` (READ, ~line 1822). Written (mirror) on z/x: the xelector `pos_z` (READ, `bv_menu_input.c` ~1336).

**Keys seen today (RAN)**
- `KEY_PRESSED: 112` (p): toggles `render_mode`. Used to get to 2D.
- `KEY_PRESSED: 122` (z): writes `pos_z` and `current_z` (clamped to the desk's z minimum, 0 here). This is the key that produced the blank 2D on the base build.
- `KEY_PRESSED: 110` (n): fire. Fire went north; `shot_len=0` (no tracer, RAN).
- `MOUSE_EVENT: 1 770 505 1/0` + `KEY_PRESSED: 13`: New Game (RAN).
- `MOUSE_EVENT: 1 60 44 1/0` twice: In ON (RAN).
- `KEY_PRESSED: 108` / `107` (l / k): the brief expected them to walk. They did NOT move the xelector in three tries (RAN; OPEN, see section 4).

---

## 2. (b) Photo recipe for 2D and 3D (RAN)

1. Board pid: `cat <piece app>/pieces/system/board_window.pid`. Session: `grep bv_session= <piece app>/state/ui.txt`.
2. Window id: `DISPLAY=:11 xwininfo -root -tree` (RAN: 0x200003, 1157x538). Never click the owner's windows.
3. Drive by relay, never xdotool: append lines to `#.desktop/entity_menu_history/<board pid>.txt`. Write each burst, then wait with `timeout N tail -f /dev/null` (never `read -t`, pitfall 34).
4. **Freshness before every photo**: `stat -c %Y <session>/pieces/display/current_frame.txt` must be newer than the last photo and near `date +%s`. If not, the photo is stale. Say so, or press a harmless key and check again (RAN: the 10:30 frame was stale when the owner's picture was taken).
5. Photo: `DISPLAY=:11 nice -n 15 <scratch>/&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x 0x200003 <out>.png`. Copy it locally, then open it with the image viewer and say what is in it.
6. What to see, 2D (fixed build, RAN): red walls, dark floor, the xelector box (green), the hero rig as a red square in it, the imp rig as a red square, the minimap with the outline. 3D (RAN): extruded walls, hero box, imp box, minimap with the route.
7. Negative control: build the pre-fix source (`git show HEAD:<path>`) to `ops/+x/bv_render_2d.base.+x`, copy it over `ops/+x/bv_render_2d.+x`, relaunch, repeat the same steps. The base run must show the blank blue field. Restore the fixed binary, relaunch, and check the map is back.

**Relaunch**: `cd <scratch house> && DISPLAY=:11 setsid -f nice -n 15 sh @.apps/doom/open.sh` (RAN). A new session copies the engine binaries at launch, so an engine change needs a new session (READ, house rule). open.sh starts a new game (level reset).

**Compile**: stop the scratch board first (no compile while an engine runs), then the exact line from `&.widgits/board-viewer/scripts/build.sh` line 44, under `cpu_gate`: `cpu_gate <house> run <label> -- sh -c "gcc -Wall -Wextra -O2 -o ops/+x/bv_render_2d.+x ops/bv_render_2d.c ops/bv_cjk_glyph.c $(pkg-config --cflags freetype2 libpng) $(pkg-config --libs freetype2 libpng) -lm"` (RAN). Warnings in this file are old (misleading-indentation, format-truncation); check that none are in your new lines.

---

## 3. (c) Template for a new game's desk (2D-ready)

Ship these in the desk folder (book `<book>/<desk>/`):
- `cells.txt`: header `width=`, `height=`, `tile_px=`, `atlas_cols=`, `atlas_tiles=`, line `cells`, then one row per line, `F,W,D` per cell, space separated. `F` = tile slot (0 = air), `W` = wall flag (>0 = wall), `D` = rock depth.
- `cells.rgba`: tiles in one strip, `atlas_cols * tile_px` px wide, RGBA8. Size must divide evenly.
- `map.txt`: one glyph per cell, same width/height as `cells.txt`. Glyphs `a`, `b`, `c` are the only ones the extrusion table reads by letter (see traps).
- `extrusion.pdl`: `EXTRUDE | a | n` lines for the glyphs a, b, c (READ; other letters fall back to height 1).
- `events.txt` (optional): `x y r g b name index dir pattern`. A name with no sheet is drawn as a solid square in 2D.
- `cells.marker` (writer updates it on change).
- In the piece app: `pieces/world_01/state.txt` `desk_id=` and `map_id=`; `pieces/system/board_manifest.txt` `floor_z=16`; `pieces/xelector_01/state.txt` `pos_z` on the surface (17 when floor_z=16), so `current_z` agrees with the surface. A `pos_z=0` xelector gives a blank 2D (see Cause 1).

Checks, in order:
1. Start (New Game): 2D photo shows tiles (not one colour). If blank, read `current_z` and the xelector `pos_z`.
2. Press z then x (one each): the 2D picture stays (surface fallback), no blank.
3. Events rows: each sheet-less row is a square in its colour at its cell.
4. 3D photo shows the same walls.
5. Negative control on a scratch copy (base binary), so the fix is proven, not assumed.

Expected photos (attach to the commit): `2d-start.png`, `2d-after-z.png`, `2d-after-fire.png`, `3d-after-fire.png`, each with a fresh frame time.

---

## 4. (d) Traps hit in this run

1. **Blank 2D with no error.** The renderer returns success with a blue frame. Read `current_z` and the xelector `pos_z` first, not the code (RAN).
2. **New Game sets the xelector to `pos_z=0`**, below the surface (17) (RAN). Probably from the start placement; the writer is not found yet. **OPEN**: fix the start placement (the xelector should stand on `floor_z+1`), not only the renderer.
3. **The `z` key writes `current_z`** as soon as you press it, so a z press after a fine start produces the blank view. Read the state after each z press (RAN).
4. **`render_mode` absent means 3D**, not 2D. A fresh session starts 3D on the title page; press `p` (112) for 2D (RAN).
5. **`extrusion.pdl` uses the letters `W`, `D`, `f`, `~`, but the code reads only `a`, `b`, `c`.** Every Doom glyph therefore has height 1 (READ). **OPEN**: wall heights and the rock depth may not be what the author meant.
6. **Stale frames.** After a relaunch the first photo can be an old frame. Check `current_frame.txt` mtime every time (RAN: 10:30 frame reused for a 11:05 photo).
7. **Self-kill by path.** `kill` on a process list matched by the scratch path also matched the remote shell that ran the command (its own command line holds the path). Match by `readlink /proc/<pid>/cwd` only (RAN: this cut two commands short).
8. **Xelector walking keys.** `KEY_PRESSED 108` / `107` did not move the xelector in three tries with In ON (RAN). **OPEN**: which key walks the possessed hero.
9. **Sheet-less rows are red like the walls.** The `rig:asa` colour `200 40 40` and wall tile `220 40 40` look alike in 2D. **OPEN**: an outline or a different tint for rig rows.
10. **Tracer and blood pool were not proven in 2D.** The three shots went north with `shot_len=0` (RAN). The square in the fixed 2D photos at 11,70 is the live imp rig (the imp was alive in that game), not a pool.
11. **Piece boards live under the piece app.** The desk is `<piece app>/pieces/system/maps/<map>/<desk>` (READ). Do not look for it at the book root.
12. **Build without the house flags fails**, and a compile while the board runs is refused by `cpu_gate` (RAN).

---

## 5. What is proven and what is not

**PROVEN (RAN, photo opened, frame time checked)**
- The base binary with `current_z=0` draws the blank blue field (`CONTROL-base-2d-z0.png`).
- The fixed binary with the same state draws the hangar, the xelector box, the hero rig square and the imp rig square (`FIX-2d-z0-events.png`).
- The fixed binary with `current_z` absent draws the hangar (`fix-A-2d-after-newgame-in.png`).
- The fixed binary after three fire presses draws the same 2D (`FIX-2d-after-fire3.png`, shot_len 0).
- The 3D view after the same steps draws the hangar and both rigs (`FIX-3d-after-fire3.png`).

**NOT PROVEN (OPEN)**
- The blood pool and the tracer in 2D (no shot hit, no dead imp in the run).
- Walking to 11,67 with the 108/107 keys (did not move the xelector).
- The start `pos_z` of the xelector (0 at New Game) is the root of Cause 1 on every new Doom game. Fixed only in the renderer for now.
- The fix on other desks beyond the Doom case: no regression run on rpg-space, teario-make, or a map.png desk in this session.

---

## 6. Template checklist (copy into a new desk's commit message)

- [ ] `cells.txt`, `cells.rgba` (size divides evenly), `map.txt`, `extrusion.pdl` (letters a/b/c), `board_manifest.txt` `floor_z`
- [ ] xelector `pos_z` = floor_z+1 at start (or the 2D fallback covers it: say which)
- [ ] `render_mode=0` photo: tiles, not blue; minimap present
- [ ] z then x: 2D still shows tiles
- [ ] events rows: sheet-less rows as squares in their colour
- [ ] 3D photo after the same steps
- [ ] negative control with the base binary (blank) recorded
- [ ] frame time checked on every photo (current_frame.txt mtime)
- [ ] photos opened and described in the commit message

Related: `08-roadmap/design-docs`, `02-architecture/AGENT-TOOLBOX-AND-CONTROLS.md` (drive and photo tools), skill `rpg-space-board-driving`, skill `pchq-3d-board-driving`.
