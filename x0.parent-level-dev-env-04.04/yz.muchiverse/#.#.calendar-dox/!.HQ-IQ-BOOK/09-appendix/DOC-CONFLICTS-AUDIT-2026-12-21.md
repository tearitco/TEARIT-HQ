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
