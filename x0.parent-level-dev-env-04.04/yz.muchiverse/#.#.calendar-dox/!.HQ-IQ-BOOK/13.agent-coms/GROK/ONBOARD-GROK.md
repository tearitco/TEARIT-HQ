# Grok onboarding (read this first)


**FIRST (2026-12-09, owner): learn to offload small jobs to the free workers.** Read `OFFLOAD-TO-FREE-WORKERS-STEP-BY-STEP-FOR-GROK-2026-12-09.md` in this folder before anything else. It is short, simple and in numbered steps; it saves your tokens.
## START HERE: Doom hangar, the whole job (2026-12-01, supersedes the older sections below for Doom work)

> **FIRST, BEFORE ANY KEY, CLICK OR "IT DOES NOT MOVE" (2026-12-21): read `HOW-TO-DRIVE-A-BOARD-WINDOW-SELF-CONTAINED-FOR-GROK-2026-12-21.md`.** It is self-contained (you do not have Claude's skills): the two input channels, the 30-second positive control, possession with Enter, the Doom key table, and why an empty `interact_relay.txt` is normal. Game keys = `bv_keys`; window relay = buttons only.

> **PITFALLS (2026-12-22): read `PITFALLS-CHECKLIST-READ-BEFORE-EVERY-TASK-2026-12-22.md` before every task: 22 verified blockers (wrong key channel, drained relay file, unbound `]`, `\n` in bv_keys, the 16 KB harness pipe, stale-case arguments, reused photos...) with the rule for each. Add new rows when you hit one.**

> **OWNER RULE 2026-12-22 (do not repeat): never show a wall (or flat floor-texture) point of view as a test result.** A frame that is one wall or one texture filling the screen means the camera is INSIDE the geometry or too close: it is a FAILED SHOT, not evidence, and it must not go into a report, a message or a photo list. Before you photograph: put the camera where a player would stand (the possessed figure at eye height, or third person outside the walls with the level above the wall height), then check the frame has variety (frame_ascii_op COUNT: sky and floor and wall classes, no single class above about 60 percent) and only then open and present it. If the first framing is a wall, fix the camera first and say nothing about the wall shot.

> **THREE HABITS (2026-12-22), from the manager review of your reports:** (1) before you post a cause, write one line per known observation saying whether your theory predicts it; (2) test with an experiment where theory A and B predict DIFFERENT results, logging every state file they disagree about after each key; (3) a feature is done only after the PLAYER PATH (GUI trigger, verb key by bv_keys, state AND photo) and every report ends with a `NEXT-STEP-TO-THE-PLAYER:` line. Details: pitfalls rows 26 to 29.

> **SKILLS (2026-12-21): you do not have the skill loader Claude has. Read `HOW-TO-USE-CLAUDES-SKILL-FILES-LIKE-CLAUDE-DOES-2026-12-21.md`: 13 procedures with commands that RAN (key channel, photo tools, free workers, renderer rules). Match your task to the table, open the file in full (`git show claude:.claude/skills/<name>/SKILL.md` works from any worktree), and write `SKILLS-READ: <name>` in your status file.**

> **FREE WORKERS (owner 2026-12-21: use them by default): read `FREE-WORKERS-IN-THREE-COMMANDS-FOR-GROK-2026-12-21.md`. Three commands do what the old 10 steps did. Every report states WRITTEN-BY and, if you wrote more than 10 lines yourself, `SELF-WRITTEN-WHY:`.**

**Your scope is the Doom hangar only.** Not the elevator in rmmc (Claude's, parked), not the dump-key chunks (Claude's). If you find yourself in either, stop and say so.

### Read in this order (about 30 minutes; each one is short)
1. `HANDOFF-2026-12-01-TARGETED-AGENT-HOW-TO-WORK-LIKE-THIS-SESSION.md`: section 7 is your status and open list, section 8 is what not to do, section 9 is the wisdom list. Read section 9 twice.
2. `ROADMAP-DOOM-2026-12-01-FOR-GROK.md`: what exists, what is missing, the steps with their acceptance tests, and the owner's five decisions. Its status lines are the record; trust them only after you have opened the commits they name.
2b. `SIDEQUEST-DOOM-PAINTING-DETAIL-AND-SHAPE-BANK-2026-12-01-FOR-GROK.md`: a sidequest, given by the owner: better painted detail on the rigs, a bigger enemy, guns as shapes, and the shape bank (`&.widgits/concept-bank/data/shapes/shapes.pdl`, decision D198). Every shape is a bank row; no shape is written in C.
2c. `SOP-DOOM-HANGAR-STUDIO-2026-12-09.md`: the studio procedure for this line. Where the work stands, how a phase is finished, which free model to use, and what is not yet proven. Read it before starting the next shape.
2d. `CORRECTION-TUTORIAL-FORMAT-FROM-CLAUDE-FOR-GROK-2026-12-09.md` (Claude, commit 4b7cabeb5): a tutorial is data. A STEP row ends in `-`. Spoken English uses words for numbers. The VIDEO row's out field is `XO`. A film is `tutorial_film_op make` behind `cpu_gate`, never a hand-made ffmpeg. The pistol stays CONCEPT in the lesson until a photo of that thing is opened. Photos come from the Doom window only. A newer lesson or film is a new id and a new file. Do not rewrite or delete the older one. The annex page is on the window when `doom-pchq` has a map folder for `e1m2_annex` (a symlink to the piececraft annex). Without that file a desk switch falls back to Title. Film of that frame: `0.annex-page-arrival.mp4` (12.874 s, lesson `annex_arrival`).
3. `SKILL-BOARD-PHOTO-AND-DRIVING-FOR-GROK-2026-12-01.md`: how to photograph a played board from the scratch copy on debil, and the camera recipe.
3b. `SKILL-GAME-FILMS-CONTROLS-CHECKLIST-AND-TOOLS-FOR-GROK-2026-12-22.md` (2026-12-22): the film standard (the owner's complaints as rules), the controls checklist, the film-clock / clip / sfx tools and the real-physics gun design, in one page for an agent without the skill loader. Read it BEFORE you film anything.
4. The skills in `.claude/skills/`: `pchq-3d-board-driving` (camera, the stale-picture trap, In on), `game-mechanics-are-events` (the Doom page pattern, a worked example at its end), `lyfedesk-taskbar-driving` (the sound fix and how to restart the player), `debil-window-presentations` (the voiced-deck checklist).
5. `02-architecture/EVENT-ARCHITECTURE-ONBOARDING-2026-11-05.md`, its section "Worked example: the Doom hangar" (the four layers, traced on Doom).
6. The two other 2026-12-01 handoffs (`HANDOFF-2026-12-01-CLAUDE-TO-GROK-DOOM-STYLE-LEVEL-PLAYABLE-AND-PRESENTATION.md`, `HANDOFF-2026-12-01-FINAL-CLAUDE-TO-GROK-CABIN-DOOM-VOCABULARY-AND-HOW-WE-WORK.md`): they hold the vocabulary and the cabin history. Read the cabin part only as history.

### Where the Doom code is (repo, branch `claude`)
- The app: `44.xyz.01.00/@.apps/doom/`. Rules: `hangar/rules.pdl` (numbers as RULE rows). Rule op: `ops/doom_hangar_op.c`. Projection writers: `ops/hangar_events_op.c` (rig, tracer, flash, hurt, pool and lying rows). Page dispatcher: `ops/doom_page_op.c`. Events: `events/<verb>/event_pkg/pages/page_1/`, generated from `verbs.pdl` by verbgen.
- The desk (the map and the rig files): `44.xyz.01.00/@.apps/piececraft-hq/pieces/system/maps/doom/e1m1_hangar/`. The rig files `rig_asa.pdl` and `rig_imp1.pdl` are CONFIG, committed in a87ade74c.
- The 2x2 view (Shift+P, panes a to d): `pchq_board_projector.c`, commit 5accdacf4.
- Shot sound: `&.widgits/ui-sounds/` (the player, the cue writer `ui_cue_op.c`, capped at 200 lines in 90d5bc53e).
- Harness cases: `doom_*` in `&.widgits/_shared-lib/harness/cases/` (pal + case + C ops; no Python, no new `.sh`).

### What is done (each has a commit, a photo or a recording, and a harness case; check them before you repeat them)
- Panes a to d of the 2x2; rig files in git; muzzle flash (dff3faf4b); hit flash (cb6be0427); death pose (14761d555); the live sound fix (53f8eec4c); the cue cap (90d5bc53e); the random narrator face picker (15072ad08, harness `face_pick`).
- The XO deck `64-doom-feel-presentation-en-voice-ja-subs` (English voice, Japanese subtitles, 92 s): the owner has watched it and said it looks good so far.

### What is open (in the roadmap order)
- Roadmap steps 3 to 5 are committed (imp2 947b04bb4 PARTLY, the monster event pages 27486f506 DONE, the second desk e1m2_annex d9591201a PARTLY). Still open: a photo of both monsters on the real board, and a photo of desk 2. The real board is launched with `open_pchq_board.sh`, which uses `pgrep -f` across the whole house: do NOT run it without first replacing that match (it kills other processes).
- Shot sound: the recording used in the deck is not confirmed as the live path.
- Music and enemy sprites: no music exists; the MIDI source is the owner's decision (roadmap section 5). Doom's own music and WADs are not ours to ship.
- Japanese voice: not verified. Do not claim a Japanese deck.

### How to prove a result (the standard the owner set)
- Open every photo yourself and say what it shows. A subagent's "done" is a claim until you have opened its photo and read its commit.
- Check the frame time changed after the action (`stat -c %Y` on `current_frame.txt`). Bump `bv_screen_changed.txt` before you photograph, or the picture can be one action old.
- Every change has a harness case that can fail, and a sabotage run that makes it fail.
- For sound, a recording of the default sink with a silent control (-91 dB) first. A player log line is not a result.
- Say what you did NOT prove. The reports in this line that did not do that were wrong more than once.

### How to write up
- Put the commit hashes, the photo paths, the harness PASS counts (fresh verdicts), and the NOT-proven list in one message. For a progress deck, use the presentations rules: the narrator face is random per deck (presentations doc section 3c and 13b), English voice, Japanese subtitles, real photos and real sounds, XO output only.

### Managerial pitfall (2026-12-09): locks instead of the picture

A run of text checkers (`shape_lock`, `place_lock`, `pickup_lock`, `stand_lock`, `room_lock`, `shot_lock`, and the rest in `doom_shapes.pal`) pinned numbers that were already in `rules.pdl` after `doom_hangar_kit` had passed. They do not open a door, move the HUD, or finish a level. The next session starts on the photo list in `SOP-DOOM-HANGAR-STUDIO-2026-12-09.md` section 10, not on another checker.

One lock is still worth keeping: `concept_lock`, because it refuses marking demon_big, the pistol, or the shotgun RENDERED without an opened photo. Do not add a new lock for a fact a passing harness already checks. `hero_place_op` is not a lock. It copies the ledger cell onto the board hero.

South from the live cell 9,68 was refused because imp1 stands on 9,69. Engine north decreases y (`DY` for N is -1). The imp is on the south side of the player. Do not treat "north" as "into the imp."

### Next agent, read this before you film (2026-12-09 evening)

`0.hangar-key-fallen.mp4` has fallen bodies and the red key column, and no muzzle flash. The driver called `settle` on every frame, including the shots. That hid the flash for the whole sentence. The owner wants the flash visible on the fire photo and gone on the next photo. Hit redness is the same shape: one flash, then a small bloody mark scaled by health remaining, not a full-body recolor and not a hole. That mark is NOT BUILT. The procedure, the wrong cuts, and the commit traps are in `SOP-DOOM-HANGAR-STUDIO-2026-12-09.md` under "The flash was stripped" and "What made this session slow". Give Claude `doom_level1.pal`, not `doom_hangar.pal` (that suite never takes the key) and not a shell script.

### The first-person cell follows possession (A-006, ran on the Doom window 2026-12-09)

Do not press `8`. That key resets the cursor. Do not write `selector_x` or `selector_y`. The eye follows when `possessed_id=rig:asa` (In: ON) and the events file the window reads has that row. The window reads `doom-pchq/.../maps/doom/<desk>/events.txt`, not only the piececraft copy. `board_events` in `doom_event.sh` writes both. The annex folder is already one file (a symlink). After the write, the idle renderer needs relay `126` before `pos_x/pos_y` move. A turn (`hangar turn L` or `R`) changes the ledger facing and does not yaw the camera. Before a walk film, run `shot_motion_op` on the view box and open the frames. HUD text is not motion. Negative that ran: with `possessed_id=none`, a north step moved the ledger from 9,64 to 9,63 and the eye stayed at 9,64. With possession restored, the eye moved to the ledger cell. Two steps west from 9,63 to 7,63 put a wall in the frame (`/tmp/doom-photo/cell-west.png`, center-box changed=521). Do not test this on the rmmc window.

### Do not
- Do not touch the owner's live engine (pid 3172495) or send keys to his session. Do not `pkill -f`. Do not `button.sh reset`.
- Do not push, merge or reset. Commit only your own paths with the house op (`commit_scoped`), and read `git diff --cached --name-only` first.
- Do not write a state file by hand. Change game state only through its verb (the ledger rule).
- Do not add Python or a new `.sh` to the repo.

## This session is the seeded map, then a real board (2026-11-24)

Read this block first. The city block below is still true and is not the current task.

Built on `grok`, not pushed: `tearit_map_op` (`@.apps/tearit-map/ops/tearit_map_op.c`, harness case `tearit_map`, decision D124). `gen` writes a 16×16 file from an integer seed. `check` fails if the bridge cell is water. `desk` writes `cells.txt`, `cells.rgba`, `map.txt`, `events.txt`, `extrusion.pdl`, `map.ppm`, and grows `cells.marker`. `move land` appends one `MOVE` row onto a land neighbor. `move water` writes nothing and exits 4. Same seed matches. A different seed does not.

The presentation is not done. The bar is the same as `16.game/presentations/RTA-BOARD-2D-3D-VIDEO-2026-11-22.md` and `MINECRAFT-BOARD-2D-3D-VIDEO-2026-11-22.md`: a real board window, photographed with `dump_frame_png_op`, 2D (key 0) and 3D, English Kokoro, Japanese subtitles, Actor1 face on the left of the words, volumedetect not silent. A flat ppm or the offline `bv_gpu_desk_render` does not meet that bar. The owner said on 2026-11-24 to launch a full board. One board at a time. If the window stays on "Map Loading...", send `CONFIRM_START_MAP` and `CONFIRM_SET_DESK` as two writes with a wait between them (direction doc section 8, 2026-10-29). The first launch skipped that and sat on loading. After the two writes the engine log said the desk `board` had loaded.

How a board photograph is taken (ran 2026-11-24, skill `pchq-3d-board-driving`):

- The Piececraft text screen is not the board. Its `p` dump (`dump_board_frame.sh` on the engine session) shows the atlas menu. Do not use that PNG as the clip.
- The board template's projector argument must be the same name as the live peer (`board-viewer:<that name>` from `ledger_peers.+x widget`). A copied RTA template still saying `rta-board-pchq` leaves `no_session=1` and an empty canvas. The scratch fix was `args="tearit-map-board-pchq"` in the `/tmp` template, then one relaunch.
- Read `bv_session` from `board/state/ui.txt` before any key. Keys are `bv_keys <that session> <text>`. Quote the path. `&` in an unquoted path drops the directory.
- The picture is `dump_frame_png_op <window id> <png>`. Find the id with `xwininfo -root -tree`. Open the PNG.
- Key `0` toggles flat 2D and 3D. The first 2D frame was empty blue at `z:-16`. `x` raises that level, `z` lowers it. The tiles appeared at `z:1`. Do not press `r` or `t`. Do not edit the camera files.
- Frames from that run: `XO/31.Nov/nov-24/grok-24/1.seed-map/board-2d.png` and `board-3d.png`. The window title still said Robot Trap Auto. The mineral cell was not something a viewer could point at. The narrated clip stays unmade until the roadmap says a presentation is warranted. Do not start the live `rpg-edit-hq` editor to do it. Do not change the camera. The spoken line, when the clip exists, is: "Same seed, same land. The water stays water. One mineral is already in the ground."

## Next session is the cities (2026-11-22)

Read this block before the 2026-10-29 editor notes. The city work is on branch `grok`. Start at `16.game/RTA-BATTERY-CONVERSION-2026-11-21.md`, then `XO/31.Nov/nov-22/0.rta-cities-handoff.md` and `0.rta-agent-compendium.md`. Style for videos is `XO/31.Nov/nov-22/0.tsots-style-guide.md`.

What the owner corrected after the cube was built:

- Roadmap momentum means the next piece of work that makes the following piece cheaper. It does not mean `rta_momentum_op`.
- That op is a stopgap cube. A speed of 1 to 4 holds on road glyph `R` and drops to 0 off the road. Harness `rta_momentum` passed 6 of 6. It is not the driver.
- SAID 2026-11-22: a car is always driven by a living entity with an FSM, the same family as the petslike projects. The entity gets in and gets out. Outside the car it eats, sleeps, and does its other tasks. Every entity is living. No car drives itself.
- SAID the same day: the car is parts, simple now and Dustopia-scalable later, in the CDDA shape. Rows: engine or motor, gas or electric store, tires, steering, then more when a task needs them. Drive works only when the moving parts are installed and fueled. A later zoom may open a part onto a material or a molecule. This city does not run that zoom. Do not copy CDDA text or code. Do not put parts in `game_core`.
- The next piece of work is that one living driver, photographed in the car and then out of it. A third city, a planet, a model, and Minecraft wait on that.
- Centon (`@.apps/centon`, 168×254, 10 m) and the bay slice (`@.apps/bay-slice`, 163×216, 20 m) are editor books. Reopen the editor board to list them. Play still starts `game_core` and does not call the city ops.
- Cache, not in git: `#.NNEST_ASSETS/rta-sources/INVENTORY.pdl`. Jerusalem old city and a Giza box are Overpass JSON there (TSOTS). They are not painted. Talks: TSOTS for Bible lands, tearitco for Centon, JBEZ for Dogpatch, JBYOND for the Mars parallel. Actor1 remains the only narrator face until the owner names another crop.
- Do not turn on a world clock. Do not change the camera. Commit on `grok` by path from the grok worktree.

The 2026-11-10 skyland and crew lane is `ONBOARD-2026-11-10-SKYLAND-AND-CREW.md` in this folder. Read it before touching `bp_op`, `crew_op`, or the Centroid docs. The editor notes below are still the camera and the board.

Written 2026-10-29 after a live pass on `rpg-edit-hq`. The next Grok
session reads this file and does not re-derive the items below. Longer
notes from the same pass sit next to it:
`2026-10-29-direction-3d-editor-and-test-loop.md`.

House root, quote it:

```
/home/no/Desktop/github/work/NNEST-12.00/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00
```

Book root is `#.#.calendar-dox/!.HQ-IQ-BOOK/`. Commits for this agent
go on branch `grok` with an explicit pathspec. The live checkout is
often `claude` and dirty. Do not switch it. Do not `git add` under
`xyzfs/users`. Do not launch a second board while one engine is
starting. Nice heavy work (`nice -n 15`). Stop only the pids you
started.

## What the house is building

A book is a game. A page is a map. Address form is `book:page`. The
page file is the entity list. 3D is that same page stood up. Events
are blueprintz event pages. Actor names live in that game's own db
layer, never the shared trunk `actors.pdl`. The pc-hq camera is the
owner's. Do not restore an old yaw, pitch, or zoom on pc-hq. The
edit board's own session camera is a different file and is fair to
drive while testing.

`rpg-edit` opening any book is still roadmap item E in
`16.game/ROADMAP-2026-10-27-GAMES-STORE-CHAIN-AI.md`. The pivot is
`16.game/GAMES-AS-BOOKS-AND-THE-EDIT-PIVOT-2026-10-28.md`.

## The editor, as of this pass

App: `@.apps/rpg-edit-hq`. Launch:

```
nice -n 15 sh @.apps/rpg-edit-hq/board/open_board.sh
```

The daemon `rpg_edit_hq.+x` may already be running. Do not start a
second one. The demo town is book `rpg-edit-hq`, rooms in
`rooms.pdl`: Islands (`start`), Bank, Store, Hotel, School, Cabin.
`ops/edit_last.sh` remembers the last book and page. A missing or
dead row resolves to `rpg-edit-hq` page `start`. The edit instance's
map folder currently contains only `rpg-edit-hq`, so a remembered
`mcl-hq` does not open that game yet. The window still opens the
demo map.

On 2026-10-29 after the drive test, Harold was left in the Bank at
`12,13`. Re-read `state/trainer.txt`. Do not trust this sentence
after the next session.

## How to see the board

Three pictures. They are not the same file.

| What you want | File | What a real one looks like |
|---|---|---|
| 2D map the game painted | `<app>/state/scene.raw` plus `scene.receipt.txt` | Edit Bank frame was 1360×440, wood floor, one sprite. rpg-space's is 400×416 and has hundreds of colors. |
| 3D view a person sees | `dump_frame_png_op <window_id> out.png` on the board window | Edit window was about 1260×556, thousands of colors. |
| Key `p` | `dump_board_frame.sh` writes `/tmp/entity-menu-frame.png` from `pieces/display/rgb_frame_2d.raw`, else `rgb_frame.raw` | On both rpg-space and the edit board, `rgb_frame.raw` was almost black (2 colors). That is not a failed paint. |

`scrot` is black on the GL path. A PNG that did not change is not
proof the state failed. Read `trainer.txt` and `events.txt` first.

## How to move the player and the camera

Tested 2026-10-29 on the edit board. In: was ON. INT flag was 1.
Control was the player.

Arrows are codes 1000 left, 1001 right, 1002 up, 1003 down. The
agent relay band 200–203 does not move the xelector. `xdotool key
Right` on the window also did nothing.

The move that sticks is one line on the **board session** relay, then
a wake:

```
<bv_session>/pieces/apps/player_app/interact_relay.txt
1001
126
```

`bv_session=` is in `@.apps/rpg-edit-hq/board/state/ui.txt`. Right
moved Harold from Islands `3,4` to `4,4` and the xelector followed.
Up from that cell went through a door into the Bank at `12,13`.
Writing the same arrow only on `<app>/state/interact_relay.txt` steps
him and the xelector pulls him back, so `trainer.txt` looks unchanged.
Proof of a real step is a new `STEP|trainer|...` line in
`state/events.txt`.

Camera, same session, key code on the app relay (`state/interact_relay.txt`)
because the daemon forwards `1`–`4` with `board_cam_key`:

- `49` is key `1`. It set `camera_mode=1`, `cam_yaw=180`, `cam_pitch=6`. The picture went from looking down into a room to eye level: sky, grass, a building.
- `50` is key `2`, same pitch 6.
- `51` is key `3`, free roam, starts at pitch -90 (straight down).
- `52` is key `4`, pitch -90.
- `q` / `e` yaw by 10. `r` / `t` pitch by 10. `w` `a` `s` `d` pan.

The steep Bank picture was pitch, not a stuck player. Do not write
pc-hq's camera to "fix" the edit board.

## Reuse: a harness and an FSM, not another handwritten session

A playability fact that was proved by hand gets written down once as
a pal harness (`&.widgits/_shared-lib/harness/`: a `.pal`, a
`cases/<name>.pdl`, the shared case and verdict ops). Run from that
folder: `prisc <name>.pal`, then read `results/<name>.txt.verdict.txt`.

Use these. Do not retype the relays they already cover.

| pal | what it is |
|---|---|
| `edit_last.pal` | last book row, or Islands when the row is missing or the book is gone |
| `edit_doors.pal` | the door FSM. Table is `@.apps/rpg-edit-hq/doors.fsm.pdl`. Checker is `ops/edit_doors.sh`. The proved row is Islands `4,4` + up (`1002`) to Bank `12,13`. An unproved door is exit 2. `scene-self black` fails, `scene-self good` passes. |
| `edit_open.pal` | read-only `book:page`. Checker is `ops/edit_open.sh`. Real listing: `rpg-space` page `bridge`, event `col_breach`, 7 pages, 15 events. The order after that is `ROADMAP-EDITOR-2026-10-29.md`. |

Add the next proved door as one `RULE` row, then one `must` line in
`cases/edit_doors.pdl`. Do not invent Store, Hotel, School, or Cabin
until a `STEP` line exists.

## Choice: `find` does not run a harness (2026-10-29)

The owner left the wiring decision to this agent. The choice is: `harness_bank_op find` stays a ranked list. It does not exec the top pal.

Why. The rank is hand-written synonyms and slots, times a Laplace weight from old PASS and FAIL rows (`08-roadmap/design-docs/HARNESS-BEHAVIOR-BANK-DESIGN.md`). A nearby word can rank a heavy pal first. That folder also holds harnesses that drive a live game (`play_rpg_space_fridge.pal`, digipet day-tick). A search that runs them would move a trainer or start a board. The design itself says nothing reads the bank except `find`, and that a planner which runs pals is not built.

What does run. A session runs a pal by name when the work is that pal: `prisc edit_last.pal` or `prisc edit_doors.pal` from `&.widgits/_shared-lib/harness`. Those two do not touch a live board, a live trainer, or `xyzfs/users`.

What would change the choice. A `SAFE | scratch` row on a behavior seed, a `find` that refuses every entry without that row, and one named command that runs only the winner. Not a fuzzy search with a side effect. That command is not built. Do not build it on a guess.

Known play is an FSM, not a new C brain. States are pages (`start`,
`bank`, `store`, `hotel`, `school`, `cabin`). A transition is one
arrow plus the door that fired, stored as event-page or case rows.
`FSM for the known, GOAP for the new` (`13.agent-coms/2026-10-13/NOTE-FROM-CLAUDE-to-opencode-and-grok-pipeline-direction.md`).
The Islands door walk is known. It belongs in that table. A bump, a
view that disagrees with `trainer.txt`, or a book the editor cannot
open yet is a failed row, not a reason to rediscover the path.

The 2D check inside the harness is `scene.raw` size and a color count
above the black-buffer floor. The 3D check stays a window dump only
when a board is already open. Key `p` is not either check.

## Where the next session starts

Skip the dump-path and the movement-path work. Build the harness and
the door FSM first, then use them for playability and the editor:

1. UI. The board chrome (In, book, page, pets, chat) against the 3D
   view. What a person cannot tell from the picture.
2. Playability. Walk the Islands doors (Bank, Store, Hotel, School,
   Cabin) and record which steps bump. One arrow, one `STEP` line,
   one window dump when the picture is the question.
3. Editing state. What a save writes today (`last_book.txt`,
   `trainer.txt`, the page file) and what an edit of one entity row
   should change in both the 2D scene and the 3D view.
4. Roadmap item E. `rpg-edit` still cannot open another book. The
   row remembers `mcl-hq`. The map folder does not contain it.

A presentation, when one is actually asked for, goes in
`/home/no/Desktop/github/work/XO/!.PRESENTATIONS/<prefix>.<name>/`
with `snapshots/`, `manifest.txt` (`file | seconds | caption`), and
`REPRODUCE.md`. Render with the archive copy of
`make_presentation_video.py`. The 2026-10-29 cut is
`30.edit-board-page-bank/`. Do not build one for a black `p` frame.

## Dropdown thumb sits in the menu (owner frame, 2026-10-29 23:00)

The book menu on the edit board is open. The scroll thumb is in the
middle of the rows. On pc-hq it sits at the right of the menu. Do not
invent a new scrollbar. Two existing paths already draw this thumb.

The taskbar / dock menu (`layout_dock_bar` in
`_.monads/_.livedesk-taskbar/ops/khtpm_core_render.c`) is the one that
looks right. When the list scrolls it adds `DD_STRIP_W` (62) to the
menu width and sets each row to `col_w - DD_STRIP_W`. The `^` / `v`
arrows and the thumb live in that strip, to the right of the labels.

The edit board does not take that path. Its book rows are
`<item class="dropdown-child">` inside `<sidebar id="rail">` of
`@.apps/rpg-edit-hq/board/pchq-board.xhtpm`. Those are laid out by the
sidebar dropdown pass in the same C file (the comment that starts
"menu shape: a windowed list"). That pass sets the row width to the
trigger width, caps it at 320, and registers the generic bar at
`dw + 66`. The bar is then not at the right edge of the painted rows.
`.dropdown-child { width: 210px }` is in both `pchq-board.css` files.

A second thumb is the pet column. `<row id="side-l" class="ov-scroll">`
registers `generic_sbar_register` on the pinned bar's own width
(same file, the `ov-scroll` comment, 2026-10-23). The book menu opens
on top of that column, so the pet thumb draws through the middle of
the menu. pc-hq's board has no `ov-scroll` pet bar.

Fix with those two pieces. Do not add a third scrollbar, and do not
bring back the pals commit that capped a dropdown at 12 rows and
never drew a thumb (`04-bugs/bug_bounty.md`, 2026-09-22). While a
dropdown scope is open, skip the `ov-scroll` register. Give the
sidebar dropdown the same `DD_STRIP_W` split the dock menu already
uses, so the row width and the thumb share one menu width.

The see stage missed this. A long menu is not done when the labels
are distinct. The thumb has to be on the right of the rows, the same
place pc-hq puts it.

## Do not redo

- Do not treat key `p` as the 2D or the 3D picture.
- Do not use arrow codes 200–203.
- Do not launch `mcl-hq` to test the editor.
- Do not edit `petslike_core.c` for an editor slice.
- Do not mint, rename, or delete pets.
- Do not stage runtime files (`*.pdl` state, logs, `scene.raw`, pid
  files) into a code commit.
