---
name: film-success
description: Use BEFORE making any film, video or presentation in the house (the Terumon pageant, tutorial films, battle clips), and AFTER any success, to save the skill and the memory the same day. What worked in the Terumon pageant film (2026-12-30), the standing rule, who did which part (from the record), and the merit rows.
---
# Film success: what worked, and the standing rule

## Standing rule (owner, 2026-12-31): record learnings in the entity folder
After ANY film job (success or failure), record what was learned with the entity's own op, in the same session:
`@.apps/org-chart/ops/+x/entity_save.+x <entity> "<learning>" [script files the entity made]` (run from `44.xyz.01.00`).
It appends a dated line to `entities/<id>/learnings.md`, writes an `OWNER` row for each script file named (scripts an entity makes are owned by it), and versions the entity folder in its own gitlet repo (`entities/<id>/.gitlet`, author = the entity). Film scripts (scene rows, captions, render settings) are kept in the entity's `film-scripts/` folder, never only in `/tmp` or XO. Harness case `entity_save`.

## Standing rule (owner, 2026-12-31)
After any success, save a **skill** and a **memory** the same day:
1. The skill = how to do it again: commands, file paths, order, traps.
2. The memory = who did what, and what the record shows (commit, file, measured fact). Never a guess.
3. Reward the person the house way: one append-only row in `lucky/MARKS.md` in the house data folder, format `date | team | merit | what the report shows`. At three merit rows since a team's last reward, the duckling writes `TO BOSS: REWARD <team> why` (`24.org-chart-chat/DUCKLING-WATCH-AND-MARKS-2026-12-29.md`).
4. Anything not private goes into this repo and is pushed; private notes stay in the house data folder.

## What worked in the Terumon pageant film (record)
- Film: `XO/32.Dec/dec-29/0.terumon-pageant.mp4`, measured 237.000 s, h264 video, mono aac.
- Pipeline (`44.xyz.01.00/&.widgits/_shared-lib/ops/film_op.HOWTO.md`): `film_check_op` (facts first, stop on FAIL) -> `film_op voice` (one Kokoro WAV per line) -> `film_op music` (beds and stings from `gala_synth`) -> `film_op plan` (timeline, crowd, mix rows) -> `crowd_synth` -> `film_mix_op` (ducking) -> `film_op still` (look at one frame) -> `film_op video` -> ffmpeg mux.
- Timing: one millisecond clock; each line's length sets its start; music ducks under speech.
- Full how-to, voice-sync notes and gaps: `x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK/08-roadmap/design-docs/TERUMON-PAGEANT-FILM-HOW-TO-2026-12-31.md`.
- Review: `presentation-stylist` (a second reviewer watches and listens; approval file beside the film).

## Who did which part (record only)
- **Chaewon**: the gala music rows (commit `dbda565a5` message). Team notes: `team-memory/chaewon.md`.
- **Tool code** (`film_op.c`, `film_mix_op.c`, `film_check_op.c`, `crowd_synth.c`, `gala_synth.c`): commit `dbda565a5`, git author `tearitco`, AI-agent trailer; who wrote which line is not recorded.
- **Clown**: the bat-and-skeleton clip storyboards and effect table: `.claude/skills/battle-cutin-films/archive/` (`film-fx.md`, `cutin.md`, `fx-map.md`). Team notes: `team-memory/clown.md`.
- **Mila**: the house mime and film reviewer; keeps the Terumon Void and Nil note. Team notes: `team-memory/mila.md`.
- **Clone**: film reviewer; FX snapshot in the battle archive (`fx.pdl`, `tmojio_fx_op.c`). Team notes: `team-memory/clone.md`.

## Merit rows (2026-12-31)
    2026-12-31 | chaewon | merit | Terumon pageant film (XO dec-29, 237 s, h264 + aac) made with the film tools; gala music rows credited in commit dbda565a5 (from the commit record; film.pdl not found; not rerun)
    2026-12-31 | clown | merit | battle-cutin archive: storyboards film-fx.md and cutin.md and effect table fx-map.md behind the bat-and-skeleton clip (from the skill record; not rerun)
Mila and clone: no new row (no verified result of theirs in this record; clone's 2026-12-29 merit row stands). Chaewon and clown have one row each; a reward note needs three.

## Gaps
- The pageant `film.pdl` is not in git or XO: the mp4 cannot be rebuilt exactly.
- No automatic audio-video sync check; one voice per film in `film_op`.
- The 10-second two-character practice render on the render host was NOT done (see the how-to, section 10).

## RULE (JB 2026-12-31): never lose or delete a film script
Every film keeps its source beside it and in the repo: scene rows, captions, speaker list, render script, voice and music settings (media files stay out of git). Without the script a film cannot be remade or tweaked. The Terumon pageant film lost its film.pdl this way.
