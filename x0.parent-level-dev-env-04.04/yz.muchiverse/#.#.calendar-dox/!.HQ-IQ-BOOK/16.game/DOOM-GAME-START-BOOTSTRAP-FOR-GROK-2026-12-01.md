# Doom game start bootstrap, for Grok, 2026-12-01

Scope: how the Doom book (`doom`, desk `title`, then desk `e1m1_hangar`) starts, what Teropoly does as precedent, and the exact steps to run. It does NOT claim the Doom board plays. Nothing here has been checked in the live window.

Labels: **READ** = read in code this session (file and line given). **RAN** = run, output shown. **NOT RUN** = written from code, not executed here. **NOT BUILT** = does not exist.

Paths are relative to the house root `44.xyz.01.00/` unless they start with `#.` (then they are in `yz.muchiverse/`).

## 1. The files that define the title page and the start event (READ)

| What | File | Line / content |
|---|---|---|
| Title map (glyphs) | `@.apps/piececraft-hq/pieces/system/maps/doom/title/map.txt` | drawn with `New Game` at x=3 y=7 |
| Bar cells (the menu) | `@.apps/piececraft-hq/pieces/system/maps/doom/title/bar.txt` | line 1: `1  New Game  3  7  on-click`; line 2: `2  Quit  3  10  on-click` |
| Title event row | `@.apps/piececraft-hq/pieces/system/maps/doom/title/events.pdl` | line 3: `EVENT \| x=3 y=7 glyph=N type=0 \| trigger=on-click cmds=start_game` |
| Title event verb | `@.apps/piececraft-hq/pieces/system/maps/doom/title/ev/1/verb.txt` | `start_game` |
| Start cell | `@.apps/piececraft-hq/pieces/system/maps/doom/title/START.txt` | `x=0 y=0 note=no floor cell` (title has no start) |
| Hangar start cell | `@.apps/piececraft-hq/pieces/system/maps/doom/e1m1_hangar/START.txt` | `x=9 y=66` |
| Book list of desks | `@.apps/piececraft-hq/pieces/system/maps/doom/game.pdl` | `desk_1_id = title`, `desk_2_id = e1m1_hangar` |
| Start verb (the real code) | `@.apps/piececraft-hq/ops/doom_event.sh` | `start_game\|restart_game` at lines 198-206: `mode=on`, `revive_all`, `reset_state`, `set_world_desk e1m1_hangar`, `one_desk e1m1_hangar`, `autosave` |
| Click dispatch | `@.apps/piececraft-hq/ops/pc_menu_input.c` | line 426-432: the event runs only when `#.desktop/khtpm_play_mode.state.txt` says `mode=on`; line 444: `sh doom_event.sh <cmds>` with no arguments |
| Inbox handler | `@.apps/piececraft-hq/ops/pc_menu_input.c` | line 1169: `CONFIRM_SET_DESK:<desk>` |
| Launcher (LIVE: writes live state) | `@.apps/doom/open.sh` | writes `pieces/world_01/state.txt` by sed (`map_id=doom`, `desk_id=title`), runs `doom_event.sh start_game`, then overwrites the inbox with `CONFIRM_SET_DESK:title`, then opens the board |

Note on the title click: `title/events.pdl` line 3 says `cmds=start_game`, and `pc_menu_input.c` line 432 only runs it when play mode is `mode=on`. Behaviour with `mode=off` was not traced.

## 2. Teropoly precedent (READ)

Teropoly's start is a popup inside the window, not a shell verb.

- `@.apps/deskopoly/nav.pdl` line 14: `start-state` = `deskopoly_ctl new_game, setup_reset` (choices persist across New game; setup_reset gives 3 players, seed 7).
- `@.apps/deskopoly/nav.pdl` line 27: the popup buttons, top to bottom, including `START GAME`.
- `@.apps/deskopoly/tests/dsk-new-game.pdl` lines 6-7: `STEP | press | label:New game`, then `STEP | expect | @.apps/rpg-edit-hq/state/game_ui.txt | contains | players, then START | 15`. The press is by label, and the result is checked on screen and in the state file.
- `@.apps/deskopoly/ops/deskopoly_driver.c` line 375 (adds the `New game` button) and line 428 (`new_game` handler).
- Harness case: `&.widgits/_shared-lib/harness/cases/deskopoly.pdl` line 11: `EXPECT_OUT | new game seed=7,players=4 | a-game-starts-and-records-its-seed`.

Difference: Teropoly's start goes through a setup screen in the window and is checked by a labelled press. Doom's start is a shell verb (`doom_event.sh start_game`) and the event row is only the trigger. Doom has no setup screen and no start harness case yet.

## 3. Ledger caveat (READ, a finding, not fixed here)

`doom_event.sh` writes game state with `printf` and `sed`: `pieces/system/maps/doom/state.pdl` (hp, ammo, keys) and `world_01/state.txt`, and `deadpool.pdl`. The NO-GHOST rule (`02-architecture/NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07.md`) says state should be ledger rows. Doom is a new game, so this is a rule break to fix later, not a blocker for the start path. `doom_event.sh` also has no `state.pdl` declaration.

## 4. What I changed

Nothing in the live house. No data row was added: the title row and the `start_game` verb already exist, so there was no missing row to add. No C was written. No live state, window or process was touched.

## 5. Scratch check of the start verb (RAN)

Scratch house: `/tmp/claude-1000/-home-no-Desktop-github-work-NNEST-12-00-x0-parent-level-dev-env-04-04-yz-muchiverse/7b08b66b-958a-463b-8f95-3d7fb88d6ae4/scratchpad/house` (copy of `ops/`, `pieces/system/` and `world_01/state.txt`). `doom_event.sh` derives the house from its own location, so it wrote only inside that copy.

Command (run inside the scratch house root):

    sh ./@.apps/piececraft-hq/ops/doom_event.sh start_game doom title

Output (exit 0):

    #.desktop/khtpm_play_mode.state.txt   -> mode=on
    pieces/system/widget_cmds/inbox.txt   -> CONFIRM_SET_DESK:e1m1_hangar
    maps/doom/state.pdl                   -> hp=100 ammo=50 keys=0 battle=0 armor=0
    pieces/world_01/state.txt             -> map_id=doom, desk_id=e1m1_hangar
    maps/doom/autosave/                   -> deadpool.pdl, state.pdl

So the start verb sets play mode on, resets the three values, and points the world at the hangar. That is all it does. It does not load the map into the window; the window reads the inbox.

## 6. Steps for Grok (each step: command, expected output, status)

Step A. Confirm the title and hangar rows are where this doc says (READ, no run):

    grep -n "start_game" "@.apps/piececraft-hq/pieces/system/maps/doom/title/events.pdl"
    # expect: line 3, trigger=on-click cmds=start_game

Step B. Run the start verb in a SCRATCH copy only (RAN above). Expected output is the block in section 5. Do not run it against the live house while the owner's editor may be open.

Step C. Start the live window (NOT RUN here; it writes live state and opens a window). Run under `cpu_gate` as the handoff says:

    cpu_gate 44.xyz.01.00 run doom-open -- sh "@.apps/doom/open.sh"

    # expect: state updated (desk_id=title then the inbox ends with CONFIRM_SET_DESK:title), then the board window opens
    # check after: cat "@.apps/piececraft-hq/pieces/system/widget_cmds/inbox.txt"  -> CONFIRM_SET_DESK:title (the inbox is read by the window; an empty file means it was consumed)

Step D. Confirm play mode before clicking New Game (RAN by reading the file only):

    cat "#.desktop/khtpm_play_mode.state.txt"
    # expect: mode=on (if mode=off, the click in pc_menu_input.c line 432 does nothing; see section 1)

Step E. Click New Game in the window with the relay, not xdotool (NOT RUN). Take a dump before and after:

    relay_drive <pid> run <script>     # script: STEP | press | label:New Game
    # expect in the dump: the hangar desk (E1M1 Hangar), and a state change in state.pdl (hp=100)
    # a null result needs a positive control: press label:Quit at the title is the check that the press works

Step F. Human evidence (NOT BUILT): one PNG at title, one in the hangar, each opened and looked at. A pass means the hangar shows in the main view with In: ON. The camera and POV issues are in `16.game/DOOM-FAST-FORWARD-SETUP-PLAN-2026-12-01.md` (steps 3 and 5), not here.

## 7. Blockers (list, do not fix in this doc)

1. `start_game` is a shell verb (`doom_event.sh`), not an op. A harness phase table (`playthrough_op`) runs only binaries (`DO` rows run `@.apps/<game>/ops/+x/<bin>`), so it cannot call `start_game` without a C wrapper or a shell step. Engine C is not needed for this; a wrapper op is the fix, and it is not written here.
2. `doom/state.pdl`, `world_01/state.txt` and `deadpool.pdl` are written by shell. This breaks the NO-GHOST rule and should move to ledger rows.
3. `open.sh` writes the live `world_01/state.txt` by sed before opening the window. Do not run it while the owner's editor is open without his OK.
4. The Doom window map (`e1m1_hangar/map.txt`) is not loaded by the start verb, which only writes the inbox. Whether the window draws the hangar is not verified.
5. No harness case for the Doom start exists. The one that exists, `harness/cases/doom_play.pdl`, covers the scratch shot op only (per the handoff).

## 8. Not verified

- That the Doom board plays, or that the hangar draws in the window.
- The New Game press in the live window (Step E).
- The `mode=off` branch of the title click.
- That `open.sh` opens a window in this session (not run).
