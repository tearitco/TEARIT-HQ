# Doc conflicts audit: how to send a key to a board window (2026-12-21)

Why: Grok lost hours because docs disagreed on HOW TO SEND A KEY to a 3D board window. Canonical truth: `../13.agent-coms/GROK/HOW-TO-DRIVE-A-BOARD-WINDOW-SELF-CONTAINED-FOR-GROK-2026-12-21.md` (RAN by Claude on a live Doom window). Facts: (1) game/camera keys = `bv_keys.+x <session> <text>` (writes `<session>/pieces/apps/player_app/interact_relay.txt`; the engine drains it, EMPTY is normal; verified in `bv_keys.c` lines 2 and 14); (2) window relay `#.desktop/entity_menu_history/<pid>.txt` = input to the khtpm window shell; (3) Doom keybinds have no `possess_next` (verified: `grep -n possess '@.apps/piececraft-hq/pieces/system/keybinds.pdl'` gives only `possess_commit` 13 and `possess` 57; rmmc keybinds.pdl lines 47-48 DO bind `]` `[`).
Scope: about 25 files read or grepped (187 .md mention relay words; not all read). Verdict words: WRONG, STALE, RIGHT-FOR-ITS-CASE, UNVERIFIED.

| file:line | what it says | verdict | proof | fix |
|---|---|---|---|---|
| `02-architecture/AGENT-TOOLBOX-AND-CONTROLS.md:24` (section 3 table) | `bv_keys` "does not reach the game daemon" | WRONG for Doom/piececraft (game verbs `l`, Enter did arrive via `bv_keys`) | Grok how-to section 7 (pos_x 12 -> 13, RAN) | CORRECTION inserted at line 21 |
| `02-architecture/FEATURE-INDEX-CHECK-BEFORE-BUILDING-2026-12-01.md:8` (now 10) | `]`/`[` possess_next, from rmmc keybinds | RIGHT-FOR-ITS-CASE (rmmc only), misleading for Doom; line 18 relay row is RIGHT for windows | rmmc keybinds.pdl 47-48; piececraft keybinds.pdl 34-45 | NOTE inserted at line 5 |
| `13.agent-coms/GROK/SKILL-BOARD-PHOTO-AND-DRIVING-FOR-GROK-2026-12-01.md:28-32` (section 4) | game keys and `]` over the window relay | WRONG for Doom (was a RAN result on rpg-edit-hq only) | same | already carries a CORRECTION at line 24 (written earlier today by Claude); not touched |
| `.claude/skills/pchq-3d-board-driving/SKILL.md:48` | points at the debil recipe "relay keys `]` `[` `y`" | STALE/misleading (sends game keys over the window relay) | line read | skills are read-only here: PROPOSED one-line correction, see below |
| `.claude/skills/rpg-space-board-driving/SKILL.md:139-140` | two channels table | RIGHT (matches facts 1-2) | read | none |
| `.claude/skills/{lyfedesk-taskbar-driving,debil-window-presentations,khtpm-house-standards}/SKILL.md` | window relay for bar/menu clicks | RIGHT-FOR-ITS-CASE | read | none |
| `13.agent-coms/GROK/ONBOARD-GROK.md:7,83` | pointer to the how-to; `bv_keys <session>` | RIGHT | read | none |
| `13.agent-coms/GROK/ONBOARD-GROK.md:178-200` | a THIRD channel: key codes on `<app>/state/interact_relay.txt` (app relay, "daemon forwards 1-4") | UNVERIFIED (not run today; rpg-edit era, 2026-11) | not run | none; ask Claude before use |
| `13.agent-coms/GROK/SOP-DOOM-HANGAR-STUDIO-2026-12-09.md:73` | send keys with `bv_keys`, In must be on | RIGHT | read | none |
| `18.pc-hq/3D-CONTROLS-AND-VIEWS-REVIEW-STANDARD-2026-11-19.md:19,28` | `bv_keys` preferred; "real key goes through the khtpm relay and the engine key file" | RIGHT | read | none |
| `02-architecture/RELAY-DRIVE.md`, `21.drive-doc-fix/*` | window relay clicks (`tap`) | RIGHT-FOR-ITS-CASE (khtpm windows) | read | none |
| `01-orientation/GLOSSARY.md` | has `session`; lacks xelector, possession, In: ON, board window | MISSING DEFINITIONS | `grep -n xelector` empty | defined in the new START-HERE page |
| `01-orientation/00-INDEX.md` | lists only 5 files, no first-hour page | STALE | read | pointer added |

Proposed (not applied, skills are out of scope): in `pchq-3d-board-driving/SKILL.md` line 48 add "(CORRECTION 2026-12-21: send `]` `[` `y` with `bv_keys`, not the window relay; Doom has no `]`)". Also check `06-testing/WHAT-TO-LOOK-FOR...COMPENDIUM` line 124 (rpg-space "one real key changes trainer.txt") names no channel: UNVERIFIED.

Other confusions seen: two docs name different channels for the same rpg-edit arrow (ONBOARD-GROK 178-200 vs SKILL-BOARD-PHOTO); `17.ai` and `16.game` Doom docs were not read (60-file cap not reached, time cap); AGENTS.md route table is huge and not read by Grok in order.

## PASS 2 (2026-12-22): free workers read, a script judged, Claude verified
**Method:** 222 candidate docs (234 mention relay words minus pass 1), 53 files in 6 chunks (each line prefixed `doc:LINENO:`), 6 free-worker read jobs via `oc_job_new_op` / `oc_job_op` (all ACCEPTED by the first model `subq-savant-1.4-free`; wall 459, 543, 543, 361, 875, 119 s). A script (`judge.awk`) rejects any FINDING whose quote is not on the cited line. Findings returned 22 (12, 5, 3, 2, 0, 0); the two zero chunks say NONE; chunk 6 holds three `Press ]` lines that are about rmmc, where `]` IS bound (worker right). Not covered: 7 files over 45 KB (incl. the 531 KB decision log) and the 162 candidates beyond the first 60.
| doc : line | what it says | verdict | fix |
|---|---|---|---|
| 13.agent-coms/GROK/ANSWERS-FROM-CLAUDE.md : 78 | set possessed_id with `]` (possess_next) | WRONG for Doom (no possess_next in the Doom/piececraft keybinds) | CORRECTION line under the title |
| 13.agent-coms/GROK/HANDOFF-2026-12-15-...DOOM4...: 13, 27 | banner "Press ]" | WRONG for Doom (design text; ] unbound) | CORRECTION line |
| HANDOFF-2026-12-01-...DOOM-STYLE-LEVEL...: 30, 49, 65, 97 | drive with relay_drive / arrow steps | MISLEADING: worked on a focused window only | NOTE line |
| 16.game/DOOM-MP4-HOW-TO...: 16 ; DOOM-FAST-FORWARD...: 17 ; HANDOFF-2026-11-23-...COLAB-TEARITIZATION: 32 ; 21.drive-doc-fix/TESTING-BOARD-BEHAVIOUR...: 36 ; HANDOFF-2026-12-01-FINAL...CABIN...: 83 ; 21.drive-doc-fix/PLAY-SENSE: 61 | window relay for game keys | MISLEADING (focus caveat) | NOTE line each |
| 18.pc-hq/VIEWS-LAYOUT-STUDIO...: 113, 117, 119, 125 | Enter via window relay | DROPPED: the page itself says the relay Enter works only while the window believes it has X focus (daemon-driven pets), RIGHT for its case | none |
| 06-testing/WHAT-TO-LOOK-FOR...COMPENDIUM : 39 | "4 presses by bv_keys, 4 by the window relay: camera_mode stayed 2" | DROPPED: a comparison, consistent with the facts | none |
| HARNESS-AUTHORING-GUIDE : 339 | map-view reads pieces/keyboard/history.txt | UNVERIFIED (different path, not tested) | none |
| 13.agent-coms/GROK/HOW-TO-META-CONTROL...PLAYBOOK : 67 | the wrong-channel lesson | DROPPED: that IS the lesson | none |
| 13.agent-coms/KILO/2026-09-18 and 09-23 /understanding-01 : 46, 54 | "relay injection is the house standard" | UNVERIFIED, historic (two files of the same name, September) | none |
**Counts of 22:** WRONG 3, MISLEADING 10, DROPPED 7, UNVERIFIED 2. Worker precision: quotes 22/22 existed (script); useful after verification 13/22 (59 percent); strictly wrong 3. The workers over-flag a doc that already states the caveat: keep the verification step. 9 files edited (insert-only, after the title line).
