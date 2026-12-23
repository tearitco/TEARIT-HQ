# Game films, the controls checklist and the tool framework: the skills, for Grok (2026-12-22, from the owner: "give Grok those skills too")

Grok has no skill loader. This page is the skills in one place, plus the order to read the originals. Read `HOW-TO-USE-CLAUDES-SKILL-FILES-LIKE-CLAUDE-DOES-2026-12-21.md` first if you have not (copy the loader's habits). **You do not commit** (the owner's standing rule for Grok); you draft, you photograph, you report, claude or the owner commits.

## 1. Read these, whole, in this order (paths are in the repo; the skills are `.claude/skills/<name>/SKILL.md` at the repo root)
1. skill `game-film-pov-and-tools` (the visual standard in its section 0b, camera numbers that work, play verbs, the tools, the tool framework tool_log / tool_score / tool_ab).
2. skill `controls-checklist` (128 checks: camera POVs, hero, vehicles, xelector, build, feel, gun, window/film; evidence rows are append-only; `controls_check_op ... gate <group>` before you build on a group).
3. skill `game-viewer-instructions` (every film of a game must teach the viewer to start, pause, resume, save and drive it) and `debil-window-presentations` (voice, narrator face, encode on debil).
4. HQ `16.game/DOOM-FILM-CONTROLS-CHECKLIST-AND-TOOLS-HANDOFF-2026-12-22.md`, `16.game/ANIMATION-CAPTURE-FILM-CLOCK-AND-CLIP-TOOLS-2026-12-22.md`, `16.game/GUN-REAL-PHYSICS-BULLET-POWDER-AND-SIMPLE-MACHINES-DESIGN-2026-12-22.md`, and the decision log rows D262 to D269 (`02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md`).

## 2. The visual standard (the owner's complaints, now rules; check every one before you deliver a film)
1. **The change happens when it is narrated** (a step's picture changes at the moment the voice says the move or shot; use a clip: before frame, action, after frame).
2. **Everything the voice names is shown** (an enemy, item or place: in the view or as a labelled inset thumbnail from another angle; the flying demon, `imp2`, was never in frame).
3. **A shot shows its flash** (scrub the clip from the shot's stamp; a photo after the shot cannot show it).
4. **Shots are filmed from far and the bullet moves** (a stamped `tracer` row flies a bolt along the path; `hangar shoot <dir>` from range, not next to the target).
5. **Flash and bullet point where the shot goes** (the first-person camera follows the shooter's facing; open the strip and look).
6. **Sound effects in every film** (`@.apps/doom/film/sfx.pdl`, `sfx_mix_op`; check the level with `volumedetect`).
7. Standing rules: voice (EN) + Japanese subtitles + narrator face; first person AND top-down; one film per POV; real photos, opened and described; never a wall or empty-sky frame as a result; silent mp4 = trash.
8. **Physics is real** (a physical bullet, gunpowder energy, the simple machines for the mechanism: design D269; film speed is slow motion and the film says so).

## 3. The tools that exist (BUILT and RAN; reuse them, do not rebuild; each has a harness case)
| Tool | What it does | Where |
|---|---|---|
| `play_shots_op` | plays a game with its real verbs and photographs every step (POV rows: top, first, third) | `&.widgits/_shared-lib/ops/` |
| `film_clock_op <session> set <ms>\|clear\|show` | makes the engine's animation clock a controlled input: any moment of any stamp-driven animation renders exactly | same; engine hook in `board-viewer/ops/bv_render_3d.c` (a NEW session needed) |
| `held_stamp_op` | stamps `swing` / `kick` into held.txt (the gun view model) | same |
| `clip_shots_op <script> <outdir> [--dry]` | scrubs a clip frame by frame with the film clock (T0 + k * step), clears the clock after every clip | same |
| `clip_motion_op <dir> <name> [--crop] [--mp4 out]` | motion numbers and the verdict MOVES / STATIC; writes the clip mp4 | same |
| `sfx_mix_op <voice.wav> <sfx.pdl> <out.wav>` | mixes timed sound effects under a narration step | same |
| `tutorial_film_op` | makes the voiced film from a recipe; a step may carry `anim/NNNN.mp4` | same |
| `gun_op` | the pure gun rules (fire / reload / kick / lint) | same, rules in `@.apps/doom/hangar/gun_rules.pdl` |
| `controls_check_op` | reports, gates, lints the checklist | same, data in `&.widgits/controls-check/` |
| tool framework | `tool_log_op`, `tool_score_op`, `tool_ab_op`, the work-intent bank: register every new tool and log verdicts; harness verdicts only | skill `game-film-pov-and-tools` section 4 |

## 4. Rules that cost the owner time (do not repeat)
- Every film starts from the checklist: if you lack a control or a tool, add a row to `controls.pdl` or a `WISH` row to `wishlist.txt` at that moment.
- "We pay for tokens": build a tool once, document it once (a decision-log row, the skill), a harness case with a negative control, then reuse. A one-off script is the last resort and is labelled.
- A subagent or free-worker "all green" is not evidence: re-run the case yourself and open the picture.
- Restore what you changed on the live game (state, held.txt, camera config, film clock) and prove it by checksum; the owner's windows are not yours.
- Never print keys, never open `xyzfs/users`, no Python, no new `.sh`, heavy work niced and one at a time.
- Say plainly what was NOT done. The 2026-12-22 films were told "done" before the owner watched them; four problems were found in minutes.

## 5. Open work you may take (propose first in `QUESTIONS-FOR-CLAUDE.md`)
The gun CUTAWAY film (a cross-section animation of the mechanism as a board page of simple-machine rows, design D269 section 6), `film_scene_op` (scripted scene: before frame, action clip, inset view of a named actor, sfx rows), the camera-follows-facing for first person, a harness case for the stamped bolt, `ballistics_op` and the gun-internals rows (design D269), the reload verb with its animation and sound, aim down sights. See `wishlist.txt` and the controls checklist for the full list.
