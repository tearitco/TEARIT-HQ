---
name: rpg-space-board-driving
description: How to launch, drive, photograph and test the rpg-space board (and any pets-like board window with the 3D engine) like a human does - real keys, window relay clicks, frame dumps, the helm / ship flight, the yes-no popup - and the traps that cost hours. Use before any live test, screenshot or presentation of rpg-space, rpg-dust, rpg-pet or another petslike_core.c board.
---

# Driving the rpg-space board as a person would (verified 2026-10-24)

Paths below are from `44.xyz.01.00/`. App = `@.apps/rpg-space`. Quote every path (`&` and `@` are shell characters). Full test record: `#.#.calendar-dox/!.HQ-IQ-BOOK/16.game/RPG-SPACE-HELM-INTERACTION-TEST-PLAN.md`; design of the event area: `EVENT-AREA-SELECTION-DESIGN.md`.

## 00. Use the harness: `board_ctl` (built 2026-10-24, use it instead of hand-typed xdotool/sed)

`&.widgits/board-viewer/tools/+x/board_ctl.+x` (source `board_ctl.c`, build `sh &.widgits/board-viewer/tools/build_board_ctl.sh`; header comment lists every command). Pass the app dir (`@.apps/rpg-space`).

| command | what it does / why |
|---|---|
| `preflight` | session folder alive, engine process alive (not "(deleted)"), `bv_state` lines, window MAPPED (a hidden window cannot be focused), daemon running, In: coherent with the engine's Interact mode, engine really renders after a nudge. Run first; any FAIL = you do not have control. |
| `recover` | kill the app's window/engine by pid, relaunch, wait for a live session, preflight. Worked twice on 2026-10-24 (the engine process died twice, cause unknown). |
| `key <xdotool key> [ms]` | moves the POINTER into the window (focus-follows-mouse), focuses, presses a real key, then nudges the engine 3 times (an idle engine only reads keys when woken). |
| `click <x> <y>` | pointer to the spot, then the relay `MOUSE_EVENT` press/release. Both are needed. |
| `camera <preset>` | absolute camera from `tools/camera_presets.pdl` (`iso-south`, `topdown`) written into `bv_state.txt`; the engine's camera keys are relative and `f` is not a reset. |
| `freeze` / `thaw` | stop the world so pets stop wandering (calls the game's own `stop` verb, remembers the prior running value in `state/.ctl_frozen_was`); `thaw` plays again only if it was running before (2026-11-05) |
| `engine-key <text>` | text for the ENGINE relay via bv_keys (xelector, camera, `9`); prints that it does NOT reach the daemon; use `key` for daemon behaviour (2026-11-05) |
| `expect <state[:key]> <value> [s]` | assert/wait on `<app>/state` (`flag_int.txt 1`, `trainer.txt:y 4`, `ship.txt "4 3"`). Check after EVERY action. |
| `snap <out.png> [--state a,b:key] [--same-ok]` | waits until the engine rendered after a nudge, dumps the window, writes `<out>.receipt.txt` (hash + state values); exit 3 if identical to the previous picture. |
| `manifest <dir> <steps.txt>` | builds `manifest.txt` for `make_presentation_video.py` from the receipts: captions use `{ship.txt}`, `{trainer.txt:x}` placeholders, so numbers in captions are real; fails on identical neighbours. |
| game verb `rpg_space.+x setpos <room> <x> <y>` | put the controlled character on a cell (also moves the xelector so the daemon does not walk him back). Not `place` (that is furniture). |

The reference run: `RPG-SPACE-HELM-FLIGHT` folder in the media archive (`October-24/rpg-space-helm-flight-harness-20261024/flight_run.sh`).

Order of waits that mattered: after `planet <id>` wait ~40 s (the engine reloads the book and ignores keys); after a Yes click wait ~14 s before the camera preset; after each flight key about 7 s before a snap.

## 0. Prove you have control BEFORE any presentation or claim

Do this checklist first; do not start a recording until every line is true. Write the evidence down.

1. `sed -n 's/^bv_session=//p' @.apps/rpg-space/board/state/ui.txt` prints a path **and that directory exists** (`ls -d`). Empty = no engine session (see 3).
2. `cat @.apps/rpg-space/state/flag_int.txt` = 1 and `$S/pieces/display/active_gui_is_typing.txt` = 1 when you want In: ON.
3. One real arrow key changes `state/trainer.txt` (x or y) within 2 s.
4. A window dump differs from the one before it (a stale engine session gives identical dumps for minutes - that fooled me).

## 1. The processes and files

| What | Where |
|---|---|
| the window (khtpm_core_render) | find by size: `xwininfo -root -tree \| grep ' 1260x556+'`; pid: `ps -eo pid,args \| grep '[k]htpm_core_render' \| grep rpg-space` |
| the game daemon (ticks pets, reads keys) | `@.apps/rpg-space/ops/+x/rpg_space.+x <house> <app>` (3 args = resident; one flock `state/daemon.lock`) |
| the engine (3D renderer) | `&.widgits/board-viewer/ops/+x/bv_render_3d.+x --daemon`, session dir = `bv_session=` in `board/state/ui.txt` |
| the pc-hq book/world | `@.apps/rpg-space/rpg-space-pchq/` (`pieces/world_01/state.txt` desk_id, `pieces/xelector_01/state.txt`) |
| game state | `@.apps/rpg-space/state/` (`trainer.txt` hero room/x/y, `flag_int.txt`, `flag_helm.txt`, `flag_ask.txt`, `ship.txt`, `events.txt` rows `HELM/FLY/EVENT/DOOR/STEP`, `look_ledger.txt`) |
| the window's layout | **`@.apps/rpg-space/board/pchq-board.xhtpm`** (NOT `rpg-space.xhtpm`: that one is not the board window). Live reparse: edit, wait ~5 s. |
| the window's variables | `@.apps/rpg-space/state/ui.txt` (written by the daemon) |

## 2. Input - what works and what does not

- **Real X keys work** when the pointer is over the window (focus-follows-mouse) and the window is mapped: `xdotool mousemove --window <win> 400 350; xdotool windowfocus <win>; xdotool key Up` (one cell per press; `board_ctl key` does this). Always `windowfocus` in the SAME command (focus is lost between calls; a key without focus does nothing and says nothing). Camera-aware: Up is screen-up.
- **Window clicks: move the pointer onto the element AND use the per-pid relay (board_ctl click), not xdotool click.** Append (never truncate) to `#.desktop/entity_menu_history/<pid>.txt`: `MOUSE_EVENT: 1 <x> <y> 1` then `... 0`, x,y relative to the window (dump pixel coordinates). This pressed the popup's Yes. `xdotool click` did nothing on the popup.
- The relay's `KEY_PRESSED: 200` arrows do NOT move the xelector. The engine eats arrow keys itself and empties its own relay file, so the daemon only ever sees where the xelector went.
- Engine camera/level keys: `&.widgits/board-viewer/tools/+x/bv_keys.+x <session> <text>` (`f` camera reset - also puts the engine on the FIRST desk, `c`/`v` height, `r`/`t` pitch, `z`/`x` xelector level, `8` snaps the xelector to the character, `\e` Esc). Nine `z` presses sink the camera inside the planet = solid green screen; undo with `x` x16.
- In: on/off: the `int` verb (`ops/+x/rpg_space.+x int`) is a TOGGLE - read `flag_int.txt` first. Esc in the window leaves In: (and releases the helm).

## 3. Launch / relaunch (when bv_session is empty or the dump is stale)

Something wipes `&.widgits/board-viewer/pieces/sessions/*` (the engine launcher's exit trap does `rm -rf`; seen at 03:18 on 2026-10-24 while the owner/other agents were working). The window then keeps its last frame and ignores keys (`readlink /proc/<bv_render_3d pid>/cwd` says `(deleted)`). Recipe:

1. kill the window pid, the engine daemon pid (`bv_render_3d`) and `pchq_board_projector` by **pid**, not by pattern (a `pkill -f` pattern that matches your own shell kills it).
2. `sh @.apps/rpg-space/button.sh run` opens the window (log `/tmp/rpg-space-board.log`). If it says "starting engine session" but no `bv_render_3d` appears, start the engine yourself: `cd @.apps/piececraft-hq; PCHQ_ENGINE_MODE=1 PCHQ_PKG=<abs @.apps/rpg-space/rpg-space-pchq> setsid nohup sh button.sh run > /tmp/x.log 2>&1 &` and wait ~25 s for `bv_session=` to fill.
3. restart the daemon after a rebuild: `pkill -f 'rpg_space.\+x /home'`, then `(setsid nohup ops/+x/rpg_space.+x "<house>" "<app>" </dev/null >/dev/null 2>&1 &)`. A rebuilt binary does nothing until the daemon is restarted; a rebuilt engine only after the whole session ends.
4. Put the hero where you want him by stopping the daemon, editing `state/trainer.txt` (`room= x= y=`), starting the daemon. Hero wanders at once when In: is off, so set `int` right after.

## 4. Photographs (what actually works)

- **`&.widgits/_shared-lib/ops/+x/dump_frame_png_op.+x <win> out.png`** captures the real window including the 3D canvas and the engine's own minimap (top-right). `scrot` is black on this GL path. Use it; take a dump after every key, wait 5-9 s for the 3D view to show a move (the book reloads on each flight step; the 2D map in `state/scene.raw` (400x416 RGBA) is faster).
- The engine's raw frame: `$S/pieces/display/rgb_frame.raw` (640x768 RGBA); convert with a 20-line PNG writer (zlib+struct), see the XO copy `raw2png.py` if present.
- If a dump is identical to the last, the engine session is stale (section 3). `z=-7` or a solid green/dark picture = camera inside the planet.

## 5. The helm (ship flight) in one paragraph

Hero next to the console (bridge 8,4; (7,4) or (9,4)), In: ON, press Enter -> `flag_ask=1` and a centred popup "HELM / Take the helm? Yes / No" (`events/helm/choice.pdl`, row `ask-ov` in `board/pchq-board.xhtpm`; delete the file and Enter plays the page at once). Yes (relay click, nav number, or `ops/+x/rpg_space.+x helm yes`) plays `events/helm/` (trigger `action`) -> `helm on`: the hero is put on the ship's cell in the `space` desk, the engine shows it, arrows move the hull one grid step (`FLY` rows, `state/ship.txt`), Esc (or In: off) releases the helm and lands over the planet under the ship. Planets without a `POS` row take the first free cell. Evidence rows: `state/events.txt`.

## 5b. Direct flight (second helm mode, 2026-10-24)

The popup has three rows: Galaxy / Direct / No (`events/helm/choice.pdl`; click rows at window pixels about (640,303) Galaxy, (640,331) Direct, (640,355) No - dump first and read them). Direct keeps the bridge and the camera fixed and slides the planet page under the hull (`state/direct.txt` ox oy, `tuning.pdl` `direct_max`), Galaxy moves the pilot onto the space desk. `state/helm_mode.txt` says which. Design and limits: `#.#.calendar-dox/!.HQ-IQ-BOOK/16.game/RPG-SPACE-HELM-MODES.md`. A grey map-limit box (`tuning.pdl` `map_box`) draws the planet page's edge. Test with `board_ctl expect <app> direct.txt "3 0"` after each Right key.

## 6. Traps that cost real time (all hit on 2026-10-24)

- `$S` empty after `sed` of ui.txt = no session; every `$S/...` path then points at `/pieces/...`. Always `ls -d "$S"`.
- A daemon started before the last build runs the OLD code. `ps` etime vs binary mtime.
- The helm page runs in its own process; the daemon must wait ~2 s after `helm on` before reading the xelector (stale offset = phantom FLY row). Any xelector offset other than exactly one cell is ignored.
- Hero blocked by furniture (row 4/5 of the bridge); walk (7,7) -> Up x3, or stand at (9,4). Walking through a door changes room: check `room=` in trainer.txt, not just x,y.
- `git commit -- <paths>` takes whole files; quote `&`/`@`; never `git add -A`; mp3 and screenshots/mp4 stay out of the repo (XO folder / media archive).
- Never start a second engine (`PCHQ_ENGINE_MODE` button.sh) while a launch is still bringing its own up: two starts kill each other's session folder (my probable cause of the 03:18 and 18:39 wipes; `board_ctl recover` now checks).
- Nested `strtok` loops silently skip lines (a camera preset line was never reached); use `strtok_r`.
- Do not drive the window while the owner is; say so before using `xdotool windowfocus`.

## 7. Unsolved (2026-10-24), so do not trust the engine to stay up

- The engine process `bv_render_3d --daemon` died twice in one evening (03:18 and 04:12) with no log line; once the window had also become unmapped. `board_ctl recover` rebuilds it in about 60 s. If you find the cause, write it here.
- The per-pid relay arrows (`KEY_PRESSED: 200`) are logged but do not move the xelector.
- A hidden window (`xwininfo -id <win>` says IsUnMapped) makes every key fail with `BadMatch (X_SetInputFocus)`; `xdotool windowmap <win>` shows it again.

## 8. Life, death, respawn, health bar (2026-10-25)

- Verbs: `rpg_space.+x life status|hurt <id> <n>|feed|give|take|set <id> hp N|die <id|@actor>|respawn <id|@actor>|reset`. Config `@.apps/rpg-space/life.pdl` (re-read every 2 s: drop_pct, death_mode respawn|permadeath, respawn room/x/y). Per-character state `state/life_<id>.txt`; log rows DEATH/RESPAWN/TAKE in `state/events.txt`.
- Death and respawn are event pages (`events/death`, `events/respawn`, trigger parallel) calling `life die/respawn @actor`; proof = "Play event page_1 (trigger=parallel)" in their `master_ledger.txt`. No page = C fallback.
- Health bar in the bottom entities bar: `bar.txt` 6th field ok|low|ko -> `pchq_board_projector` (`ent_N_hp_*`, `ent_N_hpb`) -> four slot variants in `board/pchq-board.xhtpm`, colours `.hpb-*` in the css. `ent_bar_hero=0` in view.pdl hides the hero. The bar lists only pets in the CURRENT room (core behaviour, owner OK'd).
- Traps: the projector does NOT respawn after kill (restart it with the same argv); CSS is read at window start only (relaunch via `board_ctl recover`); renderer ignores `border-bottom`; a line break in an item label (`&#10;`, quoted `\\n`) makes the item vanish; `snap` fails with "write failed" if the output dir is gone (mkdir it); permadeath tests leave a pet DEAD: finish with `life reset`.

## 9. Collision (first slice, 2026-10-25)
`collision.pdl` (enabled/block/contact_alt/reach/crew_*_pm), verb `rpg_space.+x collision [hit [speed]]`, event page `events/collision`, rows `COLLISION|...` in `state/events.txt`, `state/ship_damage.txt`. Test: `int` TOGGLES In: (turn it ON again), `helm direct`, then `helm lift -16` (blocked at altitude <= contact_alt). contact_alt/reach are uncalibrated guesses. Design + roadmap: BOOK 16.game/RPG-SPACE-COLLISION-AND-DESTRUCTION-DESIGN.md.

## 10. Mining, remnants, hold (2026-10-25)
`blocks.pdl` (BLOCK/TOOL), `hold.pdl`; verbs `mine <kind> <room> <x> <y> [tool]`, `destroy last|<kind> <room> <x> <y>`, `hold status|give|board|leave|store|fetch|wreck`; page `events/destroyed`; remnants are rows of `state/drops.txt` (`...|item|0|damaged|source`), collected with `life take <id> <char>` (needs the character within take_range; `life respawn <id>` puts them at 7,5). Verbs run as fresh processes: seed `rand()`. Remnants are NOT drawn in the scene yet. See BOOK 16.game/RPG-SPACE-COLLISION-AND-DESTRUCTION-DESIGN.md 7b.
Remnants in the scene (2026-10-25): extra rows in the room's events.txt (`x y r g b rem <idx> <dir> 0 *`) + frames `rem_<idx>_<dir>_0.rgba`; auto pickup within PICKUP range (blocks.pdl), they spin (spin_ms). Vehicle pieces veh_1..9 are loaded by the engine but NOT drawn in this scene, do not use them. Never send the key `1` to test (it is the first-person POV key); use `;` or the `~` nudge. CPU: each open board costs ~95 forks/s from its two prisc+x loops.
Mining (2026-10-25): key `m` (code 109, keybinds.pdl KEY | mine) = `mine here`; resource nodes = blocks.pdl NODE rows -> state/nodes.txt (delete to reseed); test the skin side by appending `109 <ms>` to state/interact_relay.txt. Map-limit cube = engine debug_land box (48x48 around the land). xdotool keys go to the ENGINE window, not the board relay.
Camera by coordinates (2026-10-25): `board_ctl camset <app> cam_pitch=-25 cam_yaw=180 cam_pan_x=5 cam_pan_y=25 cam_pan_z=140 cam_z_level=6` (or `camset <app> show`). Pan is RELATIVE to pieces/system/cam_home.txt of the live session (read it: pan_z 0 looks away from the world). Side view for the map-limit cube: pan_z home+45, pitch -25, level 6.

## 11. Keys to the skin, building, air (2026-10-25, later)
- A printable key reaches the skin ONLY through a `HOSTKEY | name | code` row in the pchq instance's `keybinds.pdl` (engine `pdl_hostkey`, appends `<code> <ms>` to `<app>/state/interact_relay.txt`). The instance folder is gitignored: edit `@.apps/rpg-space/pchq-overlay/keybinds.pdl` (open_board.sh copies it in) and copy to `rpg-space-pchq/pieces/system/` for the live run. `board_ctl key <APP> <key> [ms]`: app dir FIRST. Keys now: `m` 109 mine, `b` 98 build; `o` 111 is the context menu. The engine binary needs a copy into the session (`ops/+x/` of the session) to take new C.
- Arrow keys move the xelector, not the character; the daemon follows only a ONE-cell offset: press `8` to re-sync before testing. To test walking use `rpg_space.+x step <dx> <dy>`.
- After a rebuild the daemon is a fresh process: `ps -eo pid,etime,args | grep 'rpg_space.+x /home'` must show it, else keys do nothing and say nothing (it died once after my kill loop). Start: `cd <app>; setsid nohup ops/+x/rpg_space.+x "<house>" "<house>/@.apps/rpg-space" </dev/null >/dev/null 2>&1 &`.
- Verbs: `build here [kind]|list|kind <k>` (blocks.pdl BUILD rows; blocks are solid nodes), `env status|breach <room> [on|off]|set <room> o2 <n>` (environment.pdl, state/air.txt; choking hurts through life hurt). After an env test: `env breach bridge off`, `env set bridge o2 21`, `life reset`.

## 12. Space objects, temperature, restarting the daemon (2026-10-25, last)
- `space.pdl` ROCK/CRAFT rows seed ONCE (state/space_seeded.txt lists the ids; delete the id line and the state row to reseed). Asteroids = nodes of room `space` (cell 2 + 2*grid), the skiff = state/craft.txt. Test: `helm galaxy` (wait ~12 s), `helm move <dx> <dy>` (wait ~8 s each), `mine here` from a neighbouring grid cell, `space status|hail <id>|move`. Afterwards `helm move` back to 4,0, `helm off`, and `int` is a TOGGLE (check flag_int.txt).
- `env set <room> o2|temp <n>`, `env breach <room> [off]`, `env apply` (what events/environment runs). Top-bar tab `Air ..` = env_label of the controlled character's room, red when env_warn.
- RESTART THE DAEMON WITH A SCRIPT FILE, never a one-line `pkill -f`/`pgrep -f` (it matches your own shell): kill by exact comm `pkill -x 'rpg_space.+x'`, WAIT until `ps -eo comm` no longer lists it (the flock), then `cd <app>; setsid nohup ops/+x/rpg_space.+x "<house>" "<app>" ...`. A start that races the dying daemon exits silently ("already running"). Always confirm with `ps -eo pid,etime,comm | awk '$3=="rpg_space.+x"'`. A dead daemon looks like keys that do nothing.

## 13. Footprint and the stale atlas (2026-10-25, last)
- A book re-export must append a byte to `<desk>/cells.marker` (engine reloads by that marker's SIZE, not mtime). Wrong tiles with the right shape = stale atlas: `rpg_space.+x export3d` then wait ~20 s (or a CONFIRM_START_MAP in the instance inbox).
- The two prisc loops (board-viewer `pal/main_module.pal`, pc-hq `pal/main_module.pal`) are throttled with `read_pos` gates; their session copies and the ops copies in the session are NOT updated by editing the templates. To apply: copy the file into the session, `kill <pid>` of that loop, start `./system/prisc+x pal/main_module.pal` in the session dir with the loop's own env (read it from `/proc/<pid>/environ` before killing). Scripts used: `/tmp/claude-1000/start_bv_loop.sh` (board loop), see doc 7g.
- Measure the footprint: fork rate = delta of `processes` in /proc/stat; per-parent = poll /proc for new pids (forkwatch idea), CPU incl. reaped children = utime+stime and cutime+cstime from /proc/<pid>/stat. Target: well under 25 forks/s at idle, our processes ~10% of one core.

## 14. Any petslike board, the editor included: which key path reaches which consumer (2026-11-05)

The skill says rpg-space but the same pattern drives `rpg-edit-hq` and the other petslike boards (`board_ctl <app>`, `@.apps/<app>`). Three input paths look alike and reach DIFFERENT consumers; mixing them cost an hour:

| Path | Reaches | Does NOT reach |
|---|---|---|
| `bv_keys.+x <session> <text>` or appending to `<session>/pieces/apps/player_app/interact_relay.txt` (arrows are `1000..1003` then `126`) | the ENGINE (xelector, camera, `9`, engine-side Enter) | the daemon: it reads `<session>/pieces/keyboard/history.txt`, which only the WINDOW writes |
| per-pid window relay `KEY_PRESSED: <n>` into `#.desktop/entity_menu_history/<window pid>.txt` | the window's key handler. Esc always forwards; a normal key (Enter) is forwarded to the game ONLY while the window believes it has X focus, otherwise it ACTIVATES the focused menu item (it opened a palette submenu once; undo with its `< back` row) | a reliable "press Enter in the game" |
| physical key: `xdotool mousemove --window <win> X Y; xdotool windowfocus <win>; xdotool key Return`, then move the pointer back | everything, exactly like the owner's key (history.txt grows, the daemon reacts) | nothing; the proof to use for Enter/Esc behaviour (note the pointer position first and restore it) |

Rules that follow: (1) to test what the daemon does on Enter/Esc, use the physical key and read `state/ctl_trace.txt`, `state/active.txt` and `rpg-*-pchq/pieces/xelector_01/state.txt`; (2) pets wander even with INT on and may leave the room: `board_ctl freeze <app>` (restore with `thaw`, which plays only if the world was running) and check `room=` against the displayed desk; (3) with a character possessed the arrows move IT, release first with `9`; with `possessed_id=<pet>` (D1) Esc releases, a second Esc leaves In; (4) before compiling stop this house's engine with `cpu_gate <house> run <label> --stop-engines -- <cmd>`, and after a rebuild of `bv_menu_input` etc. run `ops/+x/bv_session_sync.+x <house>` (a session runs its own copy); (5) a harness live case saves and restores real files with `SNAPSHOT` / `RESTORE` (hash-verified); (6) commit with `commit_scoped.+x`. Details and the traps: HQ-IQ-BOOK `21.drive-doc-fix/TESTING-BOARD-BEHAVIOUR-DETERMINISTICALLY.md` and `02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md`.

## 11. Engine fixes need a NEW session (2026-11-17; pitfall 33 in HOUSE_CODE_PITFALLS)
A board session copies `ops/` when it is created and every engine respawn runs that SESSION copy, so a binary installed into `&.widgits/board-viewer/ops/+x/` does nothing for an open window. Before saying "fixed" or "regressed": `readlink /proc/<engine pid>/exe` (a path under `pieces/sessions/` is the copy), `cmp` it with the installed binary, and relaunch the board after installing. Owner standing OK: "reset it if u need always".

## rmmc editor shoot (2026-12-07)
Driving the rmmc page with `rmmc_director`: read BOOK `16.game/TUTORIAL-HARNESS-ONBOARDING-GAMIFICATION-AND-NEAR-TERM-DRIVE-PLAN-2026-11-26.md` section 19 first. Short version: switch with `load-map rmmc`, `desk rmmc-alpha`, `play`, `desk rmmc-alpha` again; the SELECTED character (left list, click it) decides who `]` drives, so verify `MOVE | asa` rows in the ledger, never the HUD `pos`; back up both ledgers first; stop only your own pids by number.

## Photographing a NEW event type or a camera angle on an rmmc board (2026-12-07, D225 clouds; learned the hard way, 3 invalid "results" before a valid one)
- `bv_keys` camera keys did nothing visible on the rmmc board (camera_mode changed in bv_state, the picture stayed first person). Use **`bv_look.+x <app dir> <house> "<text>"`** (what `rmmc_director` uses): `x y level dist yaw pitch` orbits a cell in GAME order (column row level). CORRECTED same day: `bv_look` takes GAME order everywhere (`eye col row level at col row level`, measured: `eye 160 34 126` printed world 160.5 126.5 34.5, the camera 126 up); only `scene_shot.sh` `look:eye_x/y/z` keys are WORLD (y up). Use `board_look_op`, which refuses the mixed-up triple.
- `dump_frame_png_op` reads the LAST rendered frame; the idle engine only re-renders when woken. After any projection, call `bv_look` (it wakes the engine), wait about 14 s, THEN dump. An on/off pair taken without a wake after the change gives a byte-identical picture and proves nothing.
- A difference number needs a LOCATION: `blend=difference,lutyuv threshold,bbox` in ffmpeg gives the box. My "difference 77 and 133" was Asa's idle animation (her head), not the new event. Compare only a region that excludes the animated rig, and run a KNOWN-GOOD event (a `tree:` row) through the same recipe first as the positive control; if it does not show, the rig is invalid and no claim about the new type may be made.
- The faint pale pillar near the ground and the small pale blob in the sky are pre-existing (xelector ghost, moon_01), not clouds.

## Seeing a board frame: the toolbox (2026-12-07, D226; use these BEFORE any hand-driven screenshot)
The quality-control note (`~/Desktop/🥇️.quality-control-Dec5.txt`) says: give the agent introspection and receipts, not frames to guess at. Order of use:
1. **Ask the engine in TEXT first.** `bv_render_3d` writes `pieces/display/scene_report.txt` every frame (and `scene_shot.sh` keeps it as `<out.png>.report.txt`): the desk read, `events_read`, `event_kind_<kind>=n`, `boxes_by_kind_<kind>`, `boxes_before_events`, `gpu_boxes` of `gpu_box_cap`, `gpu_models`, `gpu_box_full`, `event_budget_hit`, `eye`. One `cat` answered what three rounds of screenshots could not: **the 128-box and 80-model GPU caps were already full on the rmmc island (78 boxes before any event), so a new `tree:` or `cloud:` row is silently dropped.** `gpu_box_full=1` means NOTHING new can draw: stop and make room first.
2. **Shoot with `scene_shot.sh`** (offline render of a COPY of the live session; the live window is never touched; no wake, no wait). Camera by `look:eye_x=.. look:eye_y=.. look:eye_z=.. look:at_x=.. look:at_y=.. look:at_z=..` in WORLD coordinates (y up, a block at level L fills y L..L+1). Set `SHOT_BIN` to a CURRENT engine build (the session's own copy predates new code).
3. **Judge by numbers, not eyes:** `frame_region_op diff a b roi= ignore=..` (changed pixels and a bbox; mask the animated rig and the HUD), `count img roi= pred=white|rgb:R,G,B,tol`, `project eye= at= fov=82 size=WxH box= flipx=1` (where a world box must land; the engine draws +x to the LEFT looking toward lower rows, measured), `info`.
4. **Let the FSM do it:** `board_probe_op <house> @.apps/<book>/probes.pdl &.widgits/_shared-lib/board_probe.fsm.pdl <out>`: a CAL row (a known-good tree) runs first; if it does not show the rig is INVALID_RIG (exit 7) and every TEST is SKIPPED, never passed. Each PROBE is base shot, budget check, inject, variant shot, restore (byte for byte), locate, count, judge. Add a probe = add a data row; offline test = `shot_fake_op` + harness case `board_probe`.
5. **Camera by command:** `board_look_op <house> <app> orbit x y level dist yaw pitch` or `eye col row level acol arow alevel` (GAME order); it prints `LOOK|ok|...` or `LOOK|refused|why`.
Traps this removes: a stale frame (dump reads the last render), a camera key that does not move the picture, a difference number with no location (it was Asa's idle animation), a control that was never run, and a silent cap.

## Learned 2026-12-07/08: photographing a new event type (clouds), what bit me
- **The engine reads the SHOWN desk, and the shown desk can change under you** (the live board switched from `rmmc-alpha` to `rmmc-0001` with Ava possessed, the HUD said `rmmc:rmmc-alpha`): an `edit:` row on a scratch copy that names another desk changes nothing and the picture looks "fine, just empty". PROOF every time: `<png>.report.txt` `events_read=` must grow by the rows you added and `sky_layers=` / `event_kind_*` must show them. If it does not, you edited the wrong file.
- **`scene_shot.sh` `edit:` used to write THROUGH a symlinked directory into the LIVE desk** (`maps/rmmc`): it now localises symlinked components and refuses an edit outside the scratch tree. Still check the live file's md5 after every scratch run.
- **Pass `SHOT_BIN` (the house's current `bv_render_3d.+x`)**: a session's own engine copy predates new shaders and silently draws nothing, and writes no report at all (no `<png>.report.txt` = an old engine).
- **Fallback when the copy path does not reach the engine:** the board probe's recipe: save the live events file, append the rows, shoot, restore, `md5sum` against the saved copy (`80c4f0317ece` for the shipped rmmc desk). Do it in one command so a failure cannot leave the desk changed.
- **Never wait with a spinning loop** (`tail -s 0` per iteration froze the machine, CPU pitfalls 35): start renders with `run_in_background` or under `cpu_gate` and read the result.
- Tools for all of it: `frame_region_op`, `board_probe_op`, `board_look_op`, `tutorial_shoot_op scene` (photographs per lesson step), `tutorial_watch_op` (the lesson window's Watch button).
