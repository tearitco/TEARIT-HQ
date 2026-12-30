---
name: board-fast-driving
description: Use BEFORE pointing a camera at, photographing, or checking anything on a 3D board page (frontier, Moon, planet charlie/delta, any pchq board). The fast tools board_shot_op, board_batch_op and frame_ascii_op (one command = camera + a REAL fresh frame + PNG + a text frame), the eye-height and fog numbers, where the frontier mall, cars and planes are on the page and on the Moon, how to open a window on any page, and the traps that cost hours on 2026-12-21.
---

# Fast board driving (built and measured 2026-12-21; every number below was observed, not assumed)

> **OWNER RULE 2026-12-22 (do not repeat): never show a wall (or flat floor-texture) point of view as a test result.** A frame that is one wall or one texture filling the screen means the camera is INSIDE the geometry or too close: it is a FAILED SHOT, not evidence, and it must not go into a report, a message or a photo list. Before you photograph: put the camera where a player would stand (the possessed figure at eye height, or third person outside the walls with the level above the wall height), then check the frame has variety (frame_ascii_op COUNT: sky and floor and wall classes, no single class above about 60 percent) and only then open and present it. If the first framing is a wall, fix the camera first and say nothing about the wall shot.

Paths are from the house `44.xyz.01.00/` (quote them: `&`, `@`). Tools live in `&.widgits/board-viewer/tools/` (source `.c`, binary `+x/<name>.+x`). Build: `gcc -std=gnu11 -Wall -Wextra -Wno-format-truncation -O2 -o tools/+x/<name>.+x tools/<name>.c`.

## 1. The three tools (use these, not hand-made camdir + sleep + dump loops)
| Tool | What it does | Measured |
|---|---|---|
| `board_shot_op <session> <window id> <out.png> shot x y yaw pitch pan_x pan_y pan_z level` | sets the camera, waits until the ENGINE wrote a new frame, writes the PNG | 142 to 300 ms; prints `SHOT ok <ms>` or `SHOT stale` (an old picture: do not trust it) |
| `board_shot_op ... eye x y z yaw pitch` | EXACT eye in scene coordinates (decimals), cursor aimed at the eye's cell | same |
| `board_shot_op ... keys <text>` / `now` | press real keys (like a person) / redraw nudge | key to frame 0.39 s |
| `frame_ascii_op <session> [cols rows [x0 y0 x1 y1]]` | the current frame as TEXT: one letter per cell (S sky, K black, g grass, T tan, B brown, y grey, U blue, R red, O orange ...), COUNT per class, HORIZON row, COLOURS count, a HASH of the pixels. Use the box `30 40 760 380` to skip the HUD. Raw frame = 846x395, RGBA | checks a scene with no picture: same hash = same picture; `T` and `B` cells = the mall; `COLOURS` = coloured things (cars) in the middle band |
| `board_batch_op <session> <window id> <shots.pdl> <outdir>` | a LIST of named shots as DATA (`name | x | y | yaw | pitch | pan_x | pan_y | pan_z | level`) -> `<name>.png` + `<name>.txt` + one summary line each. Example list: `tools/shots/frontier_title_page.shots.pdl` | 3 shots in about 1 s; the free-worker / harness generator side |
Session = `bv_session=` in the window's `board/state/ui.txt` (extra windows: `@.apps/rpg-edit-hq/instances/<id>/board/state/ui.txt`, found from `/proc/<window pid>/environ` `PCHQ_PKG`). Window id = `win=` in `#.desktop/livedesk_hq_windows_<pid>.txt`. Camera is a VIEW, not game state.

## 2. Open a window on any page (no relay clicks)
Write `book=<book>` and `page=<page>` into `@.apps/rpg-edit-hq/state/last_book.txt`, run `sh @.apps/rpg-edit-hq/button.sh run` (background), wait for the NEW `livedesk_hq_windows_*.txt`, **restore the file** (its sha should be `177f96c8eb3e…` = earth-moth/civ_planet). Engine fixes only reach a NEW window. Stop only your own window by exact pid; never `pkill -f`.

## 3. The numbers (frontier page, book `0_the_title_screen`, page `frontier`, 1 cell = 1 m)
- Camera mode 3 eye height = `12 + 2 x level + 9`. Level -5 = 11 = a HUMAN eye above the ground (10). Fog hides everything beyond about 30 cells, so an overview from level 25 shows only sky.
- Yaw 180 looks toward DECREASING z (north). Positive pitch looks UP.
- The mall: sand-coloured, about x 285-370, z 204-238, raised roof structure. Proof frame: from (328,256) yaw 180 pitch 8 level -3, a row of parked cars on a road with the mall wall behind (XO copy `0.frontier-eye-level-cars-and-mall-2026-12-21.png`).
- Shape lists: full `@.apps/earth-moth/models/frontier.geom3d.txt` (1909 rows: mall 142, home 272, hotel 219, air 47, car 45, road 5 ...); coarse `frontier_lod.geom3d.txt` (59 rows, NO mall walls: looks flat); Moon-only `frontier_moon.geom3d.txt` (326 rows: LOD + all mall_, car_, air_, road_, lot_ rows).

## 4. The Moon frontier (page `planet_charlie`, backup `planet_delta`; same shapes at 1/512 scale)
- Frontier model 200,256 maps to root cell 250,99 (+0.5 for BOX centres: the loader adds 0.5). Moon mall centre about (250.756, 99.43), floor y 25.501, roofs to 25.511 (scene y = row y + 93). Human eye = floor + 0.0034.
- Proof (opened): `board_shot_op <ses> <win> out.png eye 250.756 25.5044 99.50 180 0`: cars in front of the tan mall wall, roof structure behind, Earth and Mars in a black sky. XO copy `0.moon-frontier-mall-and-cars-eye-level-2026-12-21.png`.
- The Moon copy is BAKED flat at its centre height (not tilted to the ball); the Earth's groups are lifted and turned by the frame loop (`bv_render_3d.c` ~4781), which only runs for the Earth. See roadmap doc 5u.
- To change the Moon model: edit `models/frontier_moon.geom3d.txt`, run `ops/+x/space_bodies_op.+x @.apps/earth-moth gen`, then `ops/+x/piece_scale_op.+x <house> earth-moth planet_charlie,planet_delta frontier 1` (regenerates BOTH pages and makes the engine reload).

## 5. Traps (each one cost time)
1. A state change plus the marker does NOT make the engine draw (no frame in 40 s). The relay key 126 does (0.26 s). `camdir_op` and these tools send it; any other writer of `bv_state.txt` must too (bug bounty 2026-12-21).
2. `cam_eye_*` (the exact eye) scales height by 1.5 per level away from -38: pass level -38 (the `eye` verb does).
3. The board CROPS around the cursor: with the cursor at cell 0,0 the Moon's shapes were not drawn. The `eye` verb aims the cursor at the eye's cell.
4. A ground height measured on the sphere is not the frontier's floor. Read the rows (`grep moon_f_ models/space.free.txt`).
5. Keys `+` `=` zoom in, `-` out in 3D (halve or double the height above `cam_eye_floor`); `w a s d` step half the height; `c v` scale the height 1.5 per level; `q e` yaw 10, `r t` pitch 10, `f` reset.
6. `gpu_geo_dropped` in `pieces/display/scene_report.txt`: the GPU draws the nearest 2048 shapes; page rows total about 3700.
7. Never hand-edit a page; the ledger rows and the generators are the authority.

## 6. For free swarm agents (opencode / kilo / cline workers)
A worker cannot drive a live window, so give it DATA jobs: (a) write or extend a `*.shots.pdl` list (the format above) for a page; (b) read `<name>.txt` text frames produced by `board_batch_op` and answer a question (is a mall visible: T and B cells in rows around HORIZON; how many coloured things: COLOURS); (c) draft a model file (`frontier_*.geom3d.txt`) by filtering rows of the full model by name prefix (see section 3), judged by a script (`grep -c ^GEO`) and by a shot. Job template: `.claude/skills/cline-free-worker/TASK-TEMPLATE.md`. Judge by script AND read every line; the worker never runs the live window.

## 9. After a crash or a killed desktop
The house saves its book windows (`#.desktop/window_layout.pdl`). Restore them with `cpu_gate.+x <house> run restore_windows --wait 300 -- win_layout_op.+x restore <house> #.desktop/window_layout.pdl --wait 120` (add `--dry` to see what it would open). Window ids, pids and session folders are new afterwards: re-read them. Verified 2026-12-21 (4 windows back, driver respawned).

## 10. Opening a window on a NEW book (found 2026-12-21 while making cdda-planet and df-planet)
Writing `last_book.txt` and running `button.sh run` is NOT enough for a book that is not already the window's persisted world: `open_board.sh` overwrites `last_book.txt` from the window's own `world_01/state.txt` (the first window opened on rmmc, the second on doom/title). What worked: after the window is up, append `CONFIRM_START_MAP:<book>` and then `CONFIRM_SET_DESK:<desk>` to THAT window's own `widget_cmds/inbox.txt` (the relay `open_board.sh` itself uses). A book needs no registry row: it is found by the folder layout `@.apps/<b>/<b>-pchq/pieces/system/maps/<b>/game.pdl`. Always restore `last_book.txt` (sha prefix 177f96c8eb3e) and open the PNG: the top bar says `book:<name>`.

## THE FAILURE LADDER (JB 2026-12-30: "it's important" - this is for every free-worker job)
1. **Free workers**, and **rotate machines** before giving up: a model that fails on one machine (Mac, jb desktop, Windows box) is tried on another; model names differ per machine. Never the laptop for heavy work.
2. Only when every free try on every machine has failed: **a Haiku subagent** writes it.
3. Only if Haiku fails too: **you** write it yourself.
The same script judge decides at every step. A failure is reported, never hidden. Prefer a reusable tool over a one-off.
(`oc_job_op` does this by itself: machines from `_shared-lib/oc_machines.pdl`, then Haiku, same judge. `OC_JOB_FALLBACK=off` stops the Haiku step.)
