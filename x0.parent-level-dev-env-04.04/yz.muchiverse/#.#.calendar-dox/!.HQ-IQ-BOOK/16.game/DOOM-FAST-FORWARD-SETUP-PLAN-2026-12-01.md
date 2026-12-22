# Doom fast-forward setup plan, 2026-12-01

> **NOTE 2026-12-21:** the window relay (`entity_menu_history/<pid>.txt`) reaches the 3D engine only while the window counts as focused; GAME and CAMERA keys are sent reliably with `bv_keys` (the engine key file, no focus needed). Where this page drives game keys by `relay_drive` or `KEY_PRESSED`, that worked only on a focused window. See HQ `13.agent-coms/GROK/HOW-TO-DRIVE-A-BOARD-WINDOW-SELF-CONTAINED-FOR-GROK-2026-12-21.md`.

For Grok. The shortest path to ONE playable E1M1-style level (start to end, real keys, real window), reusing what exists. Labels: READ = read in code this session; RAN = run and output seen; DOC = written here, not run; NOT BUILT = does not exist.

Rule for every step: a mechanic is an op called from an event page (D92, the game-mechanics-are-events rule), numbers are RULE rows, state is the ledger only. Test in a scratch house under /tmp, never the live editor.

## The five steps

1. **Map as data (the level).** Touch: `@.apps/piececraft-hq/pieces/system/maps/doom/e1m1_hangar/map.txt` (glyph grid, `W` = wall, extrusion `W=3`). Precedent: the `title/` desk (`title/map.txt`, `title/bar.txt`) (READ). Verified: the file exists (RAN by Grok, 2026-12-01). NOT verified: that its glyphs are the full E1M1 layout. Do NOT point `vox_op` at it.

2. **Spawn, events and the bar.** Touch: `.../doom/e1m1_hangar/events.pdl` (exists, listed this session; one `EVENT` row per trigger, shape copied from `.../doom/title/events.pdl` line 3, for example `trigger=on-click cmds=start_game`). Each verb an event calls must be an op, not a shell line. Verified: the title row shape (READ). NOT verified: spawn cell `x=9 y=66` in this file.

3. **Ops that the level calls.** Touch: `@.apps/doom/ops/doom_play_op.c` (scratch shot, keep it). Add a real verb only as a new op file or a new argv verb in the same binary, with a harness case beside it. Build the binary to `@.apps/doom/ops/+x/doom_play_op.+x` under `cpu_gate`; today that folder has no `+x/` (READ). Verified: `doom_play` harness 9/9 (Grok, RAN). NOT verified: anything on the real map.

4. **Phase table and scratch run.** Touch: a new `&.widgits/_shared-lib/harness/play/phases/doom_e1m1.phases.pdl` with `GAME | doom | doom_play_op` and one `DO` row per verb (format: header of `harness/ops/playthrough_op.c`, `DO` at lines 103-108; the game row at line 72). Run with `playthrough_op run` in a scratch house. Verified: the format (READ). NOT verified: a run (DOC).

5. **Real window, human evidence.** Touch: none in code; use the existing launcher `@.apps/doom/open.sh` (READ: it writes `CONFIRM_SET_DESK:title`) and `relay_drive <pid> run <script>` with STEP rows `in on`, `press label:New Game`, arrows. Take a dump PNG at start, middle and end, open each. The rule: the hangar must show in the main view with `In: ON` and a moved `pos` (HUD source: `bv_render_3d.c` ~2610). NOT BUILT: a passing end-to-end run. Verified: nothing yet.

## Not in this plan

- The 3D daemon restart (see the answers in the handoff, question 2).
- Film or narration (wait for step 5 evidence).
- Minecraft or Dope Wars rules (not this line).
