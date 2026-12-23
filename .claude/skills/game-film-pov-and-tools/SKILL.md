---
name: game-film-pov-and-tools
description: Use BEFORE filming, photographing or recording any game (Doom, rmmc, civ, Teario) and before building any one-off script for it. The RULE that most films show FIRST PERSON and the TOP-DOWN view, the camera numbers that were measured to work, how to play a game with its real verbs and photograph each step (play_shots_op), voices and faces (tutorial_film_op), and the TOOL FRAMEWORK (tool_log, tool_score, tool_ab, the work-intent bank, token estimates) that every new tool must be registered in, with the token accounting that explains why.
---

# Film a game: points of view, tools, and why tools beat tokens (written 2026-12-22, owner's words below)

## 0. The rules (owner 2026-12-22)
1. **Most videos of a game show BOTH the first-person view and the third-person TOP-DOWN view**, so every point of view is proven to work. A film with only one is unfinished unless it says on screen which view was skipped and why. (Also in AGENTS.md; skills `board-film-direction` and `game-viewer-instructions` point here.)
2. **Never present a wall or an empty-sky frame as a result** (older owner rule). Frame the camera, open the PNG, name the cell each figure stands on.
3. **Every presentation has a voice (owner 2026-12-22, accessibility): English narration plus Japanese subtitles, narrator face; a silent mp4 is not deliverable.**
4. **Build the tool, not the one-off.** "It is basic accounting. We pay for tokens." A tool costs tokens ONCE (write it, test it, document it); every later use costs a command line. A one-off script is paid for again by the next agent who has to rediscover it. So: register every new tool in the framework of section 4, with a harness case and a how-to, before you call the job done.
5. Offload bounded drafts (a tool with a hand-valued judge) to the free workers (skill `cline-free-worker`, `oc_job_*`), on all three machines in parallel. You judge and read every line.

## 1. The camera numbers that work (Doom hangar, RAN 2026-12-22; they are for the editor window of the rpg-edit board)
- **TOP-DOWN (third person, free camera):** `board_shot_op <session> <window> out.png shot 11 69 180 -75 0 0 4 4` (x y yaw pitch pan_x pan_y pan_z level). Shows the marine, both imps and the key at once. Other targets hit walls and show brown nothing: keep to cells inside the hangar (y 62 to 71).
- **FIRST PERSON:** keys `f` (reset), `y` (first person), then `cam_z_level` **4** (press `c` to raise, `v` to lower; levels below 3 are the void under the map, 12 is above the roof), then yaw **0** (`e` = +10 degrees, `q` = -10; yaw 180 faces the north wall). The marine at 9,66 then looks into the room: floor, key, an imp at the edge.
- **THIRD PERSON (key `u`, camera orbits behind the hero):** level 2, yaw 180 shows the marine from behind with the whole fight; yaw 90, 270 and 0 put the camera behind a hangar wall (reject those). A true Metal Gear Solid V over-the-shoulder camera (shoulder offset plus aim zoom) is NOT built.
- **ONE POV PER FILM (owner 2026-12-22):** make one film per view, set the camera ONCE (`ONCE |` row in the play script), do not switch POV at every step; put the films side by side in one XO folder. Scripts: `@.apps/doom/film/hangar_{fp,third,top}.pdl`; recipe: HQ `16.game/DOOM-FILM-CONTROLS-CHECKLIST-AND-TOOLS-HANDOFF-2026-12-22.md` section 6.
- **Traps measured the hard way:** (a) `f` resets to `<session>/pieces/system/cam_home.txt`, and a camera shot OVERWRITES it: restore it to `0 0 0 0` (a normal session's value) or `f` leaves you underground. (b) A leftover exact eye (`cam_eye_*` in bv_state.txt) puts the camera under the floor: `camdir_op eye <session> off`. (c) `board_shot_op ... now` shows the PREVIOUS draw: do a warm draw, then the real one (play_shots_op does this). (d) A new events file is read one frame late. (e) Name the figure: remove one monster's rows and see which figure leaves (I mistook imp2 for imp1 for hours). (f) Window by size 1260x556 for the editor (`xwininfo -root -tree`), not by name.

## 2. Play with the REAL verbs
- Doom: `sh @.apps/piececraft-hq/ops/doom_event.sh start_game` (fresh game), then `doom_event.sh hangar move N|E|S|W` and `hangar fire` (what a key press runs; it also rewrites the open board's events). The ledger is `@.apps/piececraft-hq/pieces/system/maps/doom/e1m1_hangar/play.txt`; numbers for captions come from `play_state.txt` next to it.
- **Back up the book's save files first and restore them by checksum after** (state.pdl, deadpool.pdl, autosave.pdl, autosave/, the hangar and annex folders, `#.desktop/khtpm_play_mode.state.txt`): `start_game` resets the game's own state. `rsync -a --delete` restores a folder exactly. Proof of the restore: the same `sha256sum` list before and after.
- Never use a scratch projection and call it gameplay. A projection run through the real ops is a fine UNIT test of marks and clips (cases `doom_anim_cue`, `doom_scale_marks`), but a film shows the real window driven by the real verbs.

## 3. Tools (reuse; do not rebuild)
| Need | Tool | Where |
|---|---|---|
| Play a script of steps and photograph each from several POVs | `play_shots_op <script.pdl> <outdir> [--dry]` (rows SESSION, WINDOW, TOOLS, POV top/first, STEP, FACTS; `--dry` prints the commands) | `&.widgits/_shared-lib/ops/` (harness case `play_shots`) |
| One photo, camera set and a NEW frame guaranteed | `board_shot_op` (`shot`, `keys`, `eye`, `now`) | `&.widgits/board-viewer/tools/` |
| Captioned frames, English voice (Kokoro on a render host), Japanese subtitles, narrator face, mp4 | `tutorial_film_op <house> frames / narrate / assemble / deliver / make` (recipe = a tutorial in `@.apps/<book>/tutorials.pdl` with a lines file; real photos go in with `--shots <dir>` named `<step>.png`) | `&.widgits/_shared-lib/ops/` |
| Pick a narrator face from the rule | `face_pick_check_op` (case `face_pick`) | harness |
| Window photo | `dump_frame_png_op <window id> out.png` | `_shared-lib/ops/` |
- Voice rule (presentations doc 3b): English voice with Japanese subtitles, never the same language twice; the Japanese VOICE is unverified. Decks are never silent (owner 2026-11-19). Output goes to XO `32.Dec/dec-N/`, files named `0.<name>`, never into the repo.

## 4. The tool framework (BUILT; learn it once, every agent uses it) and why it saves tokens
Everything a tool call teaches the house is recorded as DATA so that a later agent (or a small in-house model) can route by weight instead of by reading docs.
- **`tool_log_op`** (`&.widgits/_shared-lib/ops/`, case `tool_log`): append-only rows `DATA|task|input|op|args|verdict|tier|tokens|ts` into `&.widgits/concept-bank/state/tool_log.txt` (capped). ONLY harness-generated verdicts (PASS, FAIL, SKIP from a case or a phase table), never a transcript or a private path. Verbs `add`, `tail`, `stats`, `weights`. The `tier` says who made the call (`paid_api` = an outside model such as me, `free_worker`, `in_house`); the `tokens` field is where a measured cost goes (0 = not measured).
- **The work-intent bank** `&.widgits/_shared-lib/harness/bank-work/*.behavior.pdl`: one file per repeated job (BEHAVIOR, KEYWORDS, SYNONYM weights, a SENTENCE, a SEQUENCE of exec/read steps, COUNTS reward/punish, WEIGHT). **The WEIGHT is the FSM/ML part**: a Laplace estimate from the logged PASS/FAIL rows, `(reward+k)/(reward+punish+2k)`; `tool_log_op weights <log> <bank dir>` recomputes it. Keywords are SINGLE words (a multi-word keyword never matches); a goal word found in a sentence adds only 0.25.
- **`tool_score_op`**: ranks the bank for a goal in words and FIRES the best one only above `RULE tool_fire_min` with a margin `tool_fire_margin` (both DATA in `concept-bank/tool_rules.pdl`); a missing rule refuses; slots fill arguments from a state file. This is the in-house "ToolkenGPT": tool selection as a score, not a prompt.
- **`tool_ab_op`**: the Toolformer-style control run. A tool call is credited only if the outcome is better WITH it than WITHOUT (the harness verdict is the loss); useless calls are not credited, harmful ones are punished.
- **`mech_new_op`**: generate a whole game mechanic (verb row, event page, RULE rows, a case that can fail). **`game_new_op`**: a whole game from templates.
- **`concept-bank/tool_token_est.pdl`**: ESTIMATED tokens per route WITH and WITHOUT the route (formulas in its header: calls x 600 tokens, a doc read = 4,005 x the fraction read, "without a route" = one wrong doc read first and two extra searches). Estimates, not measurements; the ratio is what to trust.
- **Hard rules of the framework** (META-STRATEGY section 6): promotion of a concept is human-reviewed, never automatic; only harness-generated rows are training data; a model DESCRIBES, the harness scores; an outside model is a bootstrap tier that must graduate away.

### How to register a new tool (checklist; do it before the commit)
1. The op in C (no Python, no new .sh) with a header that is its usage, and a harness case with a hand-valued expectation and a mutant that fails.
2. A bank entry in `bank-work/<name>.behavior.pdl` (copy `photograph_window.behavior.pdl`; single-word keywords) and an `EST` row in `tool_token_est.pdl`.
3. Run case `work_router` and `tool_score`: they lock the existing routes; a new entry must not steal a locked goal. (2026-12-22: `work_router` already fails 1 of 40, `hai_chat-fires-22`, with or without new entries: a pre-existing red, record it, do not hide it.)
4. After a real use with a harness verdict: `tool_log_op <rules> add <log> <task> <input> <op> <args> PASS|FAIL <tier> <tokens>`; weights follow.
5. Write the how-to where the next agent looks (this skill, the AGENTS.md route row) in the same commit.

## 5. The accounting, in plain words (owner, 2026-12-22)
We pay for every token an outside model reads or writes. A film done by hand costs: reading the docs, guessing the camera, taking photos, finding that first person is underground, captioning, cutting. In this session that was well over a hundred tool calls, most of them rediscovering numbers now written in section 1. The same film from a script costs: one script file, one command, a look at the result. The tool and this page cost tokens once. Every later film pays only for what is NEW (the script rows and the captions). The bank and the log make it cumulative: each real use is a logged verdict, the weights learn which tool works for which goal, and eventually a small in-house model can route without any outside tokens at all (the attrition goal in META-STRATEGY section 1).
