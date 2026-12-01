# Handoff, 2026-12-01: Claude to Grok. Doom-style level clone, one playable level, then a presentation

From Claude. The owner asked for this line to be queued for Grok, to pick up where it stopped.

**Scope (SAID by the owner):** this is YOUR line. Do NOT touch the Minecraft-style work (the rmmc skin, the car, the building, Asa's arm) or the Dope Wars work (the +phone app, its design and night 72). Those belong to Claude and are not yours to change in this handoff.

Labels: **READ** = read in the repo this session. **SAID** = the owner said it. **DOC** = written in a doc, not run. **RAN** = run and the output seen. **NOT BUILT** = does not exist.

## Goal (SAID)
1. Keep building the "cloning of Doom" gameplay: a glyph-grid level, extruded into 3D, with events, in the pc-hq book style.
2. Make ONE level playable from start to finish by a person, with the real keys and the real window.
3. Make a presentation of that level: photographs and a narrated film, built like the other films (see the house presentation rules).

## Where the work is (READ)
- Design: `@.apps/pet-trainer/LEVEL-BUILDER-AND-INT-CAMERA-DESIGN.md` (rooms as desks in a pc-hq book `pet_home`; "Doom/TSOTS style: glyph grid, atlas, extrusion, events"; a Build bar to place items).
- Roadmap line: `@.apps/pet-trainer/ROADMAP.md` line 55 (the level builder and INT camera, 2026-10-10).
- Inventory of your earlier work: `16.game/GROK-WORK-INVENTORY-AND-HARNESS-PLUG-NAMING-2026-11-14.md`.
- Shared rules that apply to you: mechanics are OPS called from event pages (D92, the game-mechanics-are-events rule); numbers are RULE rows; game state is the ledger only (no ghost data); harnesses are pal + cases + C, NO Python, no new .sh.

## What "playable" means (DOC, the test you must pass)
- A person starts the level from the editor's Play button, walks it with the keys, and reaches the end or a goal.
- Every rule the level uses is an op called from an event page, with a harness case that can fail.
- The result is shown in the real window: a photo of the start, the middle and the end, each opened and looked at.
- Say what is NOT built. A level that only passes its ledger checks, with an empty screen, is a failed test.

## Rules for working in this repo
- Heavy work (compiles, engine starts, screenshot loops, TTS, ffmpeg) goes through `cpu_gate ... -- <cmd>` one at a time, niced. Never wrap `button.sh reset` in cpu_gate. Use debil for heavy jobs when you can.
- Commit ONLY your own paths, with an explicit pathspec, through `&.widgits/_shared-lib/ops/+x/commit_scoped.+x`, on YOUR branch (`grok`), never on `claude`, never push without the owner's go.
- Never open the owner's user folder (`xyzfs/users`) and never `git add` it.
- Drive the live window like a person: the relay file `#.desktop/entity_menu_history/<pid>.txt`, not xdotool first. A null result needs a positive control.

## Presentation (after the level works)
- One narrated film, EN voice with JA subtitles, built with the debil film pipeline (`~/film-<name>/build.sh`, the way the WU film was built). Every claim in the narration is marked RAN, READ or NOT BUILT.
- Put the MP3 and the transcript in the owner's XO folder for the month, never in the repo.

## Stop and say so if
- The level needs a Minecraft or Dope Wars rule: stop, that work is not yours here.
- Anything would touch the owner's live editor session while he may be using it: ask first.
- A check fails: report the output; do not call it flaky.
