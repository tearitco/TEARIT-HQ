# Feature index: what already exists, and where (check this BEFORE building anything, 2026-12-01)

Why this exists: we rebuilt things that were already in the house (a second possession path, a second screenshot tool, a second cabin rule). Owner 2026-12-01: "show the example in code when it exists, instead of redoing things." Rule: search this index, then the file it names, and reuse. Labels: RAN = run and seen today; READ = read in code; NOT = missing.

> **NOTE 2026-12-21:** the `]` / `[` possess rows below are true for the RMMC book only (its `keybinds.pdl`). Doom/piececraft keybinds have NO `possess_next`: only Enter (13) possesses and `9` releases, so `]` does nothing in Doom. Send game and camera keys with `bv_keys`, not the window relay (`KEY_PRESSED` is input to the window shell). Always `grep -n possess <book>/pieces/system/keybinds.pdl` first. See `../13.agent-coms/GROK/HOW-TO-DRIVE-A-BOARD-WINDOW-SELF-CONTAINED-FOR-GROK-2026-12-21.md`.

## Input, possession, camera (the game controls)
| Feature | Where (example in code) | Status |
|---|---|---|
| Possess the next rig token (Asa, Ava) | `@.apps/rmmc/rmmc-pchq/pieces/system/keybinds.pdl` line 39: `KEY | possess_next | 93` (`]`); line 40 `[` previous; line 41 `l` release | RAN today: HUD read `poss rig:asa` |
| Possess a rig row from the desk events | `&.widgits/board-viewer/ops/bv_render_3d.c` around line 1202 (D118): the xelector possesses a `rig:` row and follows its cell | READ |
| Camera follows the rig cell | `bv_render_3d.c` `desk_token_cell` (around line 1221) writes pos_x/pos_y | RAN today (HUD followed Asa) |
| Default camera mode | `bv_render_3d.c` `default_camera_mode` (line 771) | READ |
| First person / third person keys | rmmc keybinds: first person is `y`, camera keys are Y U I O P (D152); tutorial handoff `16.game/RMMC-TUTORIAL-FIRST-PERSON-DRIVE-HANDOFF-AND-ROADMAP-2026-11-26.md` | READ; first person on screen NOT yet proven for a rig |
| Engine camera key `t` clash | the engine binds `t` to pitch_up in `@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/system/keybinds.pdl` line 22: the window eats `t` before the game | RAN today (root cause of a dead `t`) |

## Driving and photographing a real window (the test method)
| Feature | Where | Status |
|---|---|---|
| Relay input (append-only) | `#.desktop/entity_menu_history/<pid>.txt`; `KEY_PRESSED: n`, `MOUSE_EVENT: 1 x y 1/0` | RAN today |
| Relay driver for a human-like run | `&.widgits/_shared-lib/ops/+x/relay_drive.+x` (and the `harness` case driver) | READ + RAN earlier |
| Photograph a window | `&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x <window id> out.png` (source `dump_frame_png_op.c`) | RAN today |
| Find a window | by size with `xwininfo -root -tree` (khtpm windows have no name) | RAN today |
| Nested display on debil (no Xvfb) | skill `.claude/skills/debil-window-presentations/SKILL.md` | RAN today (Xephyr :7 and :9) |
| Engine fresh session after an engine change | a new board session; the old one keeps the old binary (memory: reset the board to deploy engine fixes) | READ + RAN (stale frames) |
| CPU-safe launch | `&.widgits/_shared-lib/ops/+x/cpu_gate.+x <house> run <label> -- <cmd>` | READ |

## Editor and books
| Feature | Where | Status |
|---|---|---|
| The book dropdown list | `@.apps/piececraft-hq/ops/pchq_board_projector.c` (File menu, "no books match"); the book locator `&.widgits/_shared-lib/pchq_book_path.c` (`bp_list_books`: a folder with `game.pdl` under `pieces/system/maps`) | RAN today (RM sandbox listed after a real folder copy) |
| Book index rows | `pieces/system/maps.pdl` in the instance (`MAP | key | path | kind`) | READ |
| Symlinks in book folders | forbidden in code (memory: no symlinks in code); live repo still has some (`maps/rmmc`, `bay-slice`, ...): owner decision | RAN today (the trap, `book-registration` section 8 of the Grok handoff) |
| Board after a book change | the board reads the book list when it starts; relaunch to see a new book | RAN today |

## Cabin, elevator and vehicles (vox world)
| Feature | Where | Status |
|---|---|---|
| Vehicle ledger (spawn, door, enter, drive, lift) | `@.apps/vox/ops/vox_op.c`: `vspawn`, `door`, `enter`, `vlift` (VLIFT + VPOS + RIDE rows), `vpath` (walks a route), `vteleport` (scratch, see the Doom/elevator reports) | RAN (verify passes) |
| Elevator shaft and cabin in the building | `@.apps/rmmc/vox/ops/bld_op.c`: rules `shaft_dx`, `shaft_dz`, `shaft_w`, `plot_margin`, `shaft_landing`; `bld_op lift` (walker ride) | RAN (harness `elevator_ride`, `cabin_lift`) |
| Cabin verbs for keys (z x h t f) | `@.apps/rmmc/verbs.pdl` and `events/` pages from the patch `/tmp/cabin-verbs-1/cabin-verbs-rmmc-changes.patch` (scratch, NOT committed) | RAN in scratch (27/27) |
| Projection of the vox world to a page | `@.apps/rmmc/rmmc-pchq/` and `rmmc_project_op.c` (rig rows and the RIDE level fix are in scratch only) | RAN in scratch |
| Vehicle rules | `@.apps/rmmc/vox/rules.pdl` (MODEL, PART, ENGINE, SEAT, DOOR, PANEL rows); caps are 16 models, 16 engines, 128 parts | RAN |

## Doom (the Grok line)
| Feature | Where | Status |
|---|---|---|
| Start a desk | `@.apps/doom/ops/doom_start_op.c` (`doom_start_op start <desk>`) | RAN (harness `doom_start`) |
| Hangar rules, walk, shoot, death, complete | `@.apps/doom/ops/doom_hangar_op.c` (+ `hangar/rules.pdl`) | RAN in scratch (88 checks, reported) |
| Hangar events on the board (imp, hero rig row) | `hangar_events_op.c` (scratch, debil copy) | RAN in scratch |
| Hero is ASA (owner direction 2026-12-01) | not built: the hero is still a voxel placeholder | NOT |

## How to use this index
1. Search it for the feature (grep the table).
2. Open the file it names, and run its harness case if it has one.
3. Only then write new code, and add a row here for anything new.

## Camera tools for presentations (checked 2026-12-01)
| Tool | What it does | Where | Use it for |
|---|---|---|---|
| `board_ctl camset <app> key=value ... \| show` | Writes EXACT camera numbers (camera_mode, cam_yaw, cam_pitch, cam_pan_x/y/z, cam_z_level, current_z) into the session's bv_state.txt, then a redraw nudge | `&.widgits/board-viewer/tools/board_ctl.c` (header line 12) | Framing a specific cell (the cabin, Asa) without guessing keys. USE THIS FIRST. |
| `board_ctl camera <app> <preset>` | Applies a named absolute camera from a preset table | `&.widgits/board-viewer/tools/camera_presets.pdl` (rows `CAM | name | mode | yaw | pitch | pan x | pan y | pan z | level | current_z`) | Repeatable shots; add a row for a new view (for example `cabin-behind`) |
| `board_ctl snap <app> <out.png>` | Waits for a fresh frame after a nudge, dumps the window, writes a receipt (hash + state values) | `board_ctl.c` | Photos with proof of the state they show |
| `board_ctl manifest <dir> <steps.txt>` | Builds a film manifest from receipts, so caption numbers are real | `board_ctl.c` | Presentations |
| `bv_keys <session> <text>` | Relative engine keys (one char = one key) | `&.widgits/board-viewer/tools/bv_keys.+x` | Small nudges only; not for framing |
| `bv_look` | Look control | `&.widgits/board-viewer/tools/` | Not read yet for this use |

**Traps (RAN, from the rmmc attempts):** the engine's relative keys (v, c, r, pan) move the camera a little per press and drift, so repeated key runs never land on a known spot. A new session is needed after an engine change, or the frame is stale. A preset or camset must be followed by a fresh frame before the photo.

**Gap (what to build if the existing tools are not enough):** a preset row for the rmmc cabin (`cabin-behind`, `cabin-inside`) in the rmmc book's camera table, if the rmmc book has one; otherwise a row in the board tool's table. No new code is needed for that.
