# START HERE: first hour for an agent with NO skills and NO chat history (2026-12-21)

Everything here was checked against the files on 2026-12-21. Paths: `REPO` = `/home/no/Desktop/github/work/NNEST-12.00`; `H` (house root) = `REPO/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00`; `HQ` (this book) = `REPO/x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK`. Quote every path (`#`, `!`, `&`, `@` break unquoted shell words). You do NOT have `.claude/skills`: they are plain markdown at `REPO/.claude/skills/<name>/SKILL.md`; open them as documents.

## 1. The house in 10 lines
1. The house is LyfeDesk (the product name): a desktop of windows driven by text files, on a weak CPU shared with the owner's browser.
2. State is files. Game state lives only in append-only LEDGER rows; everything else is derived.
3. Programs are C ops (`.c` built to `+x/`), pal (a VM assembly) and pdl (data). No Python, no new `.sh`.
4. Apps are BOOKS of PAGES under `H/@.apps/<app>/`; windows render them with one shared renderer (`khtpm`).
5. 3D boards (Doom, planets) are an engine (`bv_render_3d`) driven through a session folder.
6. Harnesses are pal + case `.pdl` + C ops under `H/&.widgits/_shared-lib/harness/`.
7. Several agents share ONE checkout; each tool has its own git branch.
8. The owner reviews photos, not claims.
9. Free workers (`cline`, `opencode`) draft bounded data/docs/code; you judge and commit.
10. The docs lag the code: a fresh run beats a doc; fix the doc in the same commit and date it.

## 2. Definitions
- **house root / HQ book**: `H` and `HQ` above. `REPO/AGENTS.md` has the route-by-task table: read it first.
- **book / page / desk**: a book is an app's folder of pages (`.pdl`/`.chtpm` data); a page is one screen of it; a desk is the owner's workspace (a set of windows and entities).
- **board window**: a window showing a 3D board page (Doom = app `piececraft-hq`). Its 3D engine runs separately from the window.
- **session**: `H/&.widgits/board-viewer/pieces/sessions/<timestamp>-<pid>/`, one engine instance's working folder. A window's session name is `bv_session=` in its `@.apps/<app>/state/ui.txt`. An engine fix reaches only a NEW session.
- **xelector**: the cursor entity on a board (its cell is in `@.apps/<app>/pieces/xelector_01/state.txt`).
- **possession**: the xelector takes control of a figure (`possessed_id=hero_01` in that file); then game verbs act on it.
- **In: ON**: the top-bar toggle that routes keys to the game; game verbs fire only with it on and while possessed.
- **ledger / projection**: ledger = append-only authority; projection = a file derived from it (safe to delete and regenerate). A fact has ONE authority (`HQ/02-architecture/NO-GHOST-DATA-THE-LEDGER-IS-THE-AUTHORITY-2026-11-07.md`).
- **op**: a small compiled C program (`ops/+x/*.+x`) with a CLI. **event page**: a data page that calls ops for a game rule. **harness case**: a `.pdl` that runs ops and fails on a wrong result.
- **XO**: `REPO/../XO` = `/home/no/Desktop/github/work/XO/`, the owner's folder for deliverables (docs, PNG, mp4, mp3); no code. Dated subfolders like `32.Dec/dec-21/`, items named `0.<name>`.

## 3. Repo rules (12)
1. One git branch per tool (`grok` for Grok); never commit to another tool's branch or `main`.
2. Commit with explicit paths only: `H/&.widgits/_shared-lib/ops/+x/commit_scoped.+x`; never `git add -A`.
3. Never `git reset`, `stash`, `clean`, force-push or checkout across branches in the shared tree.
4. Never touch or add `xyzfs/users` (private user data).
5. Never push `user/*` branches or anything without the owner.
6. No Python; no new `.sh` (C ops, pal, pdl only). Read `H/&.widgits/_shared-lib/harness/README.md` before any harness.
7. Heavy work (compile, engine start, ffmpeg) goes through `H/&.widgits/_shared-lib/ops/+x/cpu_gate.+x <house> run <label> -- <cmd>`, niced, one at a time.
8. Free workers first for bounded drafts: `REPO/.claude/skills/cline-free-worker/SKILL.md` (pack + TASK-TEMPLATE); scratch copies only; you read every line.
9. Never report a number you did not observe; a count of a missing file is not 0.
10. Deliverables and photos go to XO, never `/tmp`.
11. Scratch work in a scratch house under `/tmp`, never the live house.
12. The doc is a claim until a harness name or a dated run backs it; on conflict the code and a fresh run win.

## 4. INPUT CHANNELS to a board window (the one that cost hours)
| Channel | Command / file | Use for | Not for |
|---|---|---|---|
| A. engine keys | `H/&.widgits/board-viewer/tools/+x/bv_keys.+x "<session abs path>" <text>` (one char = one key; `\n` = Enter) writes `<session>/pieces/apps/player_app/interact_relay.txt`, the ENGINE drains it | camera, possession, move, fire; no window focus needed | menu clicks |
| B. window relay | append `KEY_PRESSED: n` / `MOUSE_EVENT: 1 x y 1` to `H/#.desktop/entity_menu_history/<pid>.txt` | the khtpm window shell: buttons, menus, text fields; reaches the engine only when the window counts as focused | game keys |
Which keys exist is decided by the BOOK's `pieces/system/keybinds.pdl`, not the engine source: Doom has Enter (13) = possess and `9` = release, NO `]`. Full recipe, positive control and RAN numbers: `HQ/13.agent-coms/GROK/HOW-TO-DRIVE-A-BOARD-WINDOW-SELF-CONTAINED-FOR-GROK-2026-12-21.md`.

## 5. PROOF STANDARD
A report must contain: (a) CMD + OUT for each claim, pasted; (b) a BEFORE and an AFTER PNG that actually differ, saved under XO (not `/tmp`), each opened and described; (c) one sentence: "what a player can now do"; (d) WRITTEN-BY: worker or self, per file; (e) NOT-PROVEN: what you did not show. Before any "does not work" run a positive control (a key that must work, in the same window, the same minute). Prove a key by a state file changing (before and after of the same file), never by relay file size.

## 6. Where to look
| Task | Read |
|---|---|
| Any task | `REPO/AGENTS.md` route table; `HQ/ROADMAP.md` |
| Doom / Grok line | `HQ/13.agent-coms/GROK/ONBOARD-GROK.md`, then `SOP-DOOM-HANGAR-STUDIO-2026-12-09.md`, `HANDOFF-2026-12-21-CLAUDE-TO-GROK-WHERE-YOU-LEFT-OFF-AND-CDDA-DF-ON-A-3D-PLANET.md`, `HOW-TO-META-CONTROL-GROK-PLAYBOOK-LIVING-DOC.md` |
| Planet books (cdda/df/civ) | `HQ/16.game/00-INDEX.md`; `HQ/16.game/CIV-PLANET-SIDEBARS-JUMP-STATE-RIGHT-MENUS-AND-ART-PLAN-2026-12-20.md`; skill `board-fast-driving` (photo + state in one command: `board_shot_op`) |
| Harness / test | `H/&.widgits/_shared-lib/harness/README.md`; `HQ/06-testing/WHAT-TO-LOOK-FOR-ACCEPTANCE-COMPENDIUM-PER-PROJECT.md`; `HQ/21.drive-doc-fix/00-INDEX.md` |
| Rendering / camera | `HQ/18.pc-hq/3D-CONTROLS-AND-VIEWS-REVIEW-STANDARD-2026-11-19.md`; `HQ/02-architecture/AGENT-TOOLBOX-AND-CONTROLS.md` |
| What already exists | `HQ/02-architecture/FEATURE-INDEX-CHECK-BEFORE-BUILDING-2026-12-01.md` |
| CPU / slow machine | `HQ/03-pitfalls/CPU-OPTIMIZATION-PITFALLS.md` |
| Audit of conflicting docs | `HQ/09-appendix/DOC-CONFLICTS-AUDIT-2026-12-21.md` |

## 7. Traps that already cost hours
1. Window relay vs `bv_keys`: game keys go through `bv_keys` (section 4).
2. An EMPTY `interact_relay.txt` is normal: the engine drains it. Read state, not file size.
3. `]` is unbound in Doom (rmmc binds it): grep the book's `keybinds.pdl` first.
4. An engine fix reaches only a NEW window/session; an open one keeps the old binary.
5. Keys need In: ON (and possession for game verbs); the top bar must say `In: ON`.
6. A photo taken too soon shows the previous frame: wait 5-6 s after a key.
7. A scratch results folder shared by concurrent runners gets overwritten: use a per-run folder.
8. Several harness cases share one `.pal`: a change for one case breaks the siblings; run all of them.
9. `sed 's#...#...#'` with text containing `#` silently fails: insert with `sed -i "<line>r <file>"` and re-read.
10. A stale ledger copied into a scratch house gives a "bug" that is old data: build the scratch state from scratch.

## Tools that check you (built 2026-12-21, harness cases pass; run from `&.widgits/_shared-lib/harness/`, ops in `ops/+x/`)
- `grok_preflight_op.+x <house root>` : READY / NOT READY before you start (branch, opencode + cline, harness ops, prisc, the room, XO, case count, load, temperature). The house root is `.../44.xyz.01.00` (three levels up from the harness folder). `PRISC=<path to prisc>` if it is not in PATH.
- `case_table_op.+x <harness dir> <prefix> [--run] [--prisc <path>]` : ONE correct table `case | PASS/FAIL/NO_PAL/NO_RESULT | passed | failed | first FAIL line`. Several cases share one `.pal`; it runs each distinct pal once and holds a lock so two runners never share the results folder. Without `--run` it only READS old results (they may be stale: check the `+STALE` mark). Example, real baseline 2026-12-21: `case_table_op.+x "$(pwd)" doom_hangar --run --prisc <prisc>` = pass=13 fail=1 (imp2) nopal=3 (doom_hangar_fsm, _gate, _more have NO pal: nothing runs them).
- `report_check_op.+x <report.md> [--xo-dir <XO>]` : rejects a report without CMD + OUT, BEFORE and AFTER PNGs that exist, differ and are not under /tmp, PLAYER-CAN-NOW, WRITTEN-BY (+ PROVENANCE for worker), NOT-PROVEN. A status table is not a report: it fails by design. Run it on your own report before you post it.
Trap seen the day these were built: a live played ledger copied into a scratch house made half the Doom cases FAIL (the family looked broken). Always run the family with `case_table_op --run` from a clean fixture, never case by case in the shared results folder while another agent runs.

## Trap found by Grok 2026-12-21 (verified by Claude): a long compiler warning dump makes a harness case FAIL with `exit=2`
`harness_case_op` keeps only about 16 KB of a RUN row's output and then closes the pipe, so a compile that prints many warnings (a new `snprintf` truncation, say) comes back as `FAIL .../op-compiles exit=2` and every later check as `exit=127`, although a direct `gcc` of the same file exits 0. Symptom: `passed=0 failed=14` on a case that passed an hour earlier. Fix the WARNINGS in the source (Grok did, and the case passed again, RAN by both); do not edit the case. Check first: run the exact gcc line by hand and count the output lines. (The runner itself should drain the pipe: an open fix for the harness owner, not done.)

See also the full verified list for Doom/Grok work: `13.agent-coms/GROK/PITFALLS-CHECKLIST-READ-BEFORE-EVERY-TASK-2026-12-22.md` (22 rows).
