# Doom film, controls checklist and tool framework: handoff (2026-12-22, claude Sonnet 5.5)

Written so a fresh agent can continue if the session ends mid-way. Labels: **RAN** = I ran it and saw the result. **BUILT** = a file exists. **NOT BUILT** = listed, nothing exists. **SAID** = the owner's words.

## 1. What the owner asked for (SAID, 2026-12-22, in order)
1. Show **first person and third-person top-down** in most videos so every POV is proven. Make it a rule. (Done: skill `game-film-pov-and-tools` rule 1, AGENTS.md route row.)
2. **Fix voices and faces.** Every presentation needs a voice, at least for accessibility; he wants a **latest-version presentation of all features from all POVs**.
3. **Fix, polish, and make reusable tools; explain the token accounting in docs** ("we pay for tokens; a tool is paid once"). (Done in the skill, section 5 there.)
4. **A directory of tools plus FSM weights for AI/ML tool calls**, built on the in-house standards. (Reuse, do not rebuild: `tool_log_op`, `tool_score_op`, `tool_ab_op`, `mech_new_op`, bank-work, `tool_token_est.pdl`; see skill section 4.) Explain them for future agents. (Done.)
5. **Tools that give a full checklist of camera and entity/hero controls before we go further**: animated jump, climbing, flying, digging, swimming, all vehicles, the xelector (meta entity), and **build-level control** (place, select, scale, copy, delete on page entities, items, land, planets). Grow a wishlist of things I wish I had. (BUILT as data: `&.widgits/controls-check/controls.pdl`, 105 checks; `wishlist.txt`; skill `controls-checklist`.)
6. **Install whatever is needed on whatever machine so presentations always work; throw away high-MB trash (silent or bad mp4s) without asking.** (debil audited: has `render_lines.py`, Python 3.11, ffmpeg, 35 CJK fonts; nothing to install. I deleted my own silent mp4 from XO.)
7. **Gun feel:** distance shots, sights/aim used, ballistics viewable, muzzle flash, kickback, **reload, sound animations**; **gameplay must not feel slow**; if the file-based fs is the cause, say so and consider the wraith-alpha in-memory DB.
8. **Document all of it in case the first run does not finish.** (This file.)

## 2. Findings (RAN unless marked)
- **Gun feedback is half built.** BUILT: `flash` row (muzzle box, one action) and `tracer` row (thin yellow box along the shot, one action) in `@.apps/doom/ops/hangar_events_op.c`; a `shot` sound cue per fire in `@.apps/piececraft-hq/ops/doom_event.sh` (line ~503, `ui_cue_op`); hit flash and blood plate (D259, D260). **NOT BUILT:** first-person gun kickback (the hand model is static), reload (no reload verb or ammo-from-reserve logic), aim down sights, distance falloff/range display, a far camera for gun shots. These are rows `gun.*` in the checklist.
- **Speed.** The ACTION is fast: `doom_event.sh hangar move N` took 64 to 163 ms and `hangar fire` 150 ms (RAN, nice 15, 4 runs). The redraw (engine frame after the events file changes, plus the one-frame-late read) is NOT measured. So the in-memory DB is NOT justified yet; first build `latency_probe_op` (wishlist) and measure key to changed pixel. Decision rule written in check `feel.db.speed`: switch to wraith-alpha in-memory DB only if per-action ms or CPU fails the stated number.
- **Camera numbers (Doom hangar, editor window 1260x556):** top-down `board_shot_op <session> <win> out.png shot 11 69 180 -75 0 0 4 4`. First person: key `f` (reset to cam_home.txt = level 3, yaw 180), key `y`, then ONE `c` (level 4), then `e` presses for yaw (`e` = +10 degrees). With the marine at 11,67 and imp1 at 11,68: absolute **yaw 450 (27 `e`) faces imp1 close up**, yaw 360 (18 `e`) shows it small at a distance, yaw 270 faces a red object, yaw 180 faces a wall. Four `c` puts the camera at level 7, above the floor looking down (wrong).
- **Traps:** a camera `shot` overwrites `<session>/pieces/system/cam_home.txt` (restore `0 0 0 0`); `now` photos lag one draw (take two); a leftover eye override puts the camera underground (`camdir_op eye <session> off`); identify figures by removing a monster's rows (I mistook imp2 for imp1); a raw relay `w` key did not drive the game: use `doom_event.sh`.
- **First-person view was usable once the numbers above were found** (earlier note "unusable" was wrong: the cam_home trap).

## 3. Files and state (uncommitted in the working tree on branch `claude`, nothing pushed this stretch)
| Path (house `44.xyz.01.00/` unless noted) | What |
|---|---|
| `&.widgits/_shared-lib/ops/play_shots_op.c` and `ops/+x/play_shots_op.+x` | BUILT. Plays a script of steps and photographs each from several POVs (`--dry` prints the commands). Free-worker draft (opencode subq-savant, 3 jobs, all passed `play_judge.txt` 10/10), reviewed by me: fixed (a) `#` inside a line cut the line (paths contain `#`), (b) real mode waits 1.5 s after key presses. No harness case yet (`play_shots`, to write). |
| `@.apps/doom/jobs/` (play_task.txt, play_judge.txt, cc_task.txt, cc_judge.txt, `*.job.pdl`, `run_*.log`) | the worker briefs and judges; untracked scratch |
| `controls_check_op` | NOT built yet: 3 worker jobs `cc_debil/mac/jb` were running (log `@.apps/doom/jobs/run_cc_*.log`); accepted drafts land in `/tmp/ocjob_*/controls_check_op.c`; judge = `cc_judge.txt` (hand-valued). Read every line, install to `&.widgits/_shared-lib/ops/controls_check_op.c`, add case `controls_check`. If none pass: say RAN, FAILED and write it. |
| `&.widgits/controls-check/controls.pdl`, `wishlist.txt` | BUILT (data). Evidence file `evidence.txt` does not exist yet (no check has evidence; all UNKNOWN). |
| `.claude/skills/game-film-pov-and-tools/SKILL.md`, `.claude/skills/controls-checklist/SKILL.md` | BUILT |
| `AGENTS.md` | one new route row (controls, cameras, filming) |
| `&.widgits/_shared-lib/harness/bank-work/film_game_play.behavior.pdl` | written but it steals the locked goal `hai_chat-fires-22` in case `work_router`; tighten its keywords (single words, drop `play`, `game`, `camera`) before keeping it; `work_router` already fails 1 of 40 with or without it |
| `@.apps/doom/ops/doom_hangar_op.c` | D261 multi-desk chain (MAXLV 4), regression cases passed; needs a third desk, a decision-log row, a commit |
| XO `32.Dec/dec-22/` | photos `0.claude-real-play-01..08.png`, contact sheet, first-person photo; the silent mp4 was DELETED |

## 4. How to make the voiced presentation (the plan, so nobody redoes the research)
1. Scratch book with `tutorials.pdl` (rows `TUTORIAL`, `VIDEO | id | lesson | lines file | face | est_seconds | out`), a lesson file of `STEP | n | heading | text | command`, and a lines file `LINE | step | english | japanese` (both languages, different). Format: `&.widgits/_shared-lib/ops/tutorial_video_op.c` header; worked case: `harness/cases/tutorial_film.pdl` (scratch house + `tutorial_faces.pdl` copied in).
2. Photos: run `play_shots_op` with a script (POV top and POV first, STEPs = the real verbs `sh @.apps/piececraft-hq/ops/doom_event.sh hangar move E` etc.). Name or copy the photos to `<shots>/<step number>.png` (the film op wants one photo per step; make a side-by-side of first person plus top-down per step with ffmpeg `hstack` so BOTH views are on screen).
3. `tutorial_film_op <house> make <book> <video-id> <outdir> --host debil@10.0.0.16 --shots <dir> --out <XO dir>`: frames (caption + narrator face burned in), narrate (Kokoro on debil via `render_lines.py`), assemble, deliver. English voice, Japanese subtitles; the Japanese VOICE is unverified. Face: random Monster or Evil face per deck; a monster face gets `bm_george` (check `tutorial_faces.pdl` before voicing).
4. Open the frames, `volumedetect` the audio (max above -40 dB), check streams and duration. A silent file is not deliverable (owner rule).
5. **Before the real game run:** back up `@.apps/piececraft-hq/pieces/system/maps/doom/{state.pdl,deadpool.pdl,autosave.pdl,autosave/,e1m1_hangar/,e1m2_annex/}`, `#.desktop/khtpm_play_mode.state.txt`, `@.apps/rpg-edit-hq/rpg-edit-hq-pchq/pieces/world_01/state.txt` and the editor copy `@.apps/doom/doom-pchq/pieces/system/maps/doom/e1m1_hangar/events.txt`; restore with `rsync -a --delete` and prove it with a sha256sum of the tree. (2026-12-22 backups: checksum `de9152c8d7c7` earlier; `71b22244deab` for the second run, taken before `restart_game`.) A scratch backup was at the session scratch folder and may be gone: take a new one.
6. **Scenes to show (all with first person AND top-down):** start, walk, imp1 chase (baked walk clip), fire (flash, tracer, hit flash), blood plate, death on pool, imp2 (big flying demon), gun hand. Say ON SCREEN what is not built (kickback, reload, sights) rather than faking it.

## 5. Order of work for whoever continues
1. Finish the film (section 4), deliver voiced mp4 + mp3 + frames to XO `dec-22`.
2. Install `controls_check_op` from the best passing draft; case `controls_check`; run `report`; write evidence rows for what was proven today (`camera.fp.floor`, `camera.topdown.shot`, `gun.flash`, `gun.tracer`, `gun.hit.mark`, with artifacts).
3. Case `play_shots` for `play_shots_op` (the judge `play_judge.txt` is the hand-valued source).
4. Build `latency_probe_op`; decide the in-memory DB on its numbers.
5. Gun feel kit: kickback, reload verb (ammo through the ledger, an event page, RULE rows), ADS, sound for each; each with a case that can fail and a photo pair.
6. D261 chain: third desk `e1m3_crypt` (Grok's CRYPT draft in `/tmp/doom-free-monsters/CRYPT/`), decision-log row D261 (five questions), commit.
7. Commit only explicit pathspecs; the trailer is `Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>`; say which parts the free workers drafted.
