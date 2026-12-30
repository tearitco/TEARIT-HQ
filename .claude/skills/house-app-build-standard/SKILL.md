---
name: house-app-build-standard
description: Use before writing ANY new house app, op or game piece (autobattles, DSR-style desks, toys). The standards the owner has already stated, so they are never repeated: no shared headers, exec/fork ops, state in plain files, xhtpm shape, relay formats, docs as static md/html, token thrift. Written 2026-12-26; add a line every time the owner corrects you.
---

# House build standard (owner-stated; do not ask again)

## Code
- **No shared headers / no `.h` for logic.** One self-contained `ops/<name>_op.c` per verb; copy tiny helpers instead. (Owner 2026-12-26: "follow house std, exec/fork not .h".)
- **Processes, not libraries:** a manager `<module>` loops and **execs/forks** the op (`fork+exec` on Unix, `CreateProcess` on Windows, never `cmd.exe`/`system()` with `&` in paths). State lives in **plain files** (`state/game.txt` key=value, `ledger.txt` append-only, `ui.txt` published view, written tmp+rename).
- Rules are RPG-Maker-style events on registered commands; compiled code only where a command is missing.
- Windows-only changes are marked `_WIN32`; never change Unix behaviour. gcc `-std=c11 -Wall -Wextra`, zero warnings.
- Paths with `&`, spaces, `+x` are normal here: quote, or avoid a shell.

## App shape (`&.hq-apps/<name>/`)
`<name>.xhtpm` + `<name>.css` + `ops/<name>_op.c` + `ops/<name>_manager.c` + `ops/+x/*.exe` and `*.+x` + `state/` + `button.ps1` (copy dsr's; it defers to `win_toy_button.ps1`).
xhtpm: `<sidebar>`+`<panel>` pair, `database-window` class, `vars="state/ui.txt"`, `<module src="...manager.+x"/>`. Actions exec the op; the renderer **appends `'<pkg>' '<house>'`** (so the pkg dir is the first path-like arg).

## Input (relay)
`KEY_PRESSED: <decimal>` (digits ASCII, Enter 13) and `MOUSE_EVENT: <button> <x> <y> <is_press>` (no motion, no modifiers) into `#.desktop/entity_menu_history/<pid>.txt`, append-only. **Nav numbers always visible.** A drag = press at A + release at B. One verb serves mouse, click-click and numbers.

## Docs
- XO: `Desktop\XO\<MM.Mon>\<mon-DD>\N.topic-date.md` + `.html`, emoji-heavy, labels SAW/RAN/READ/GUESS/PLAN/OPEN; screenshots in a `-shots` folder.
- House copy: `!.HQ-IQ-BOOK/16.game/<NAME>-<date>/` + one line in `16.game/00-INDEX.md`. Branch `opencode-win32`; do not commit unless asked.
- **HTML is only a presentation mirror of the .md (owner views html, other machines read md). Games are NEVER written in html - they are C + khtpm (xhtpm/entities). No servers.**
- Skills go in XO as `N.skill-*.md` with frontmatter; update them instead of re-explaining.

## Working style (owner)
- Do not waste tokens: survey with one command, build, test, report short.
- Prove with a harness/ops run or a photo, not "it compiled". Never touch game saves or copy commercial art/code.
- Tell the owner before taking the screen; restore windows the screenshot tool minimized.

## Machines (owner, 2026-12-26) - KEY AUTH ONLY, never store or type passwords
| name | login | notes |
|---|---|---|
| jb | `jb@10.0.0.187` | Linux, key installed from the Windows PC; has Xephyr, gcc, emoji font, ffmpeg, xwd. Best for Linux screenshots |
| mac | `lfs.master@10.0.0.144` | Mac (from skill reusable-tools-and-swarm) |
| no | `no@10.0.0.238` | 3rd Linux, "very fast" - owner wants it for oc / cline / kilo free-worker jobs (art swarm, drafts). NOT yet key-authorized from the Windows PC: owner runs `type $HOME\.ssh\id_ed25519.pub \| ssh no@10.0.0.238 "mkdir -p ~/.ssh && cat >> ~/.ssh/authorized_keys && chmod 600 ~/.ssh/authorized_keys"` once. `oc_job_new_op` only knows debil/mac/jb/local: add `no` there when key works |
Rule: the owner types any password themselves; agents use keys. Do not write passwords into docs or skills.

## Registering a game: Toys row (standalone) + Book (rpg-edit) - verified 2026-12-26
- **Toys row (lyfedesk taskbar cell 12 "toys")**: the taskbar scans `house/*`, `house/@.apps/*`, `house/&.widgits/*` and `house/&.hq-apps/*` for a folder holding `toy.pdl` (`khtpm_taskbar_manager.c: toys_scan_one_root`). Needs only: `toy.pdl` (`SECTION | title | <label>` and `SECTION | launch | button.sh`), `button.sh` (Linux) and `button.ps1` (3-line forwarder to `_.monads/_.livedesk-taskbar/ops/win_toy_button.ps1`, which globs the single `*.xhtpm` in the folder). Exactly ONE `.xhtpm` per toy folder. Check with `powershell -File <toy>\button.ps1 check`. No C change, no registry.
- **Book (rpg-edit / piececraft board "book:" dropdown)**: no registry row. A book is found by folder layout `@.apps/<b>/<b>-pchq/pieces/system/maps/<b>/game.pdl` (`GAME | label`, `n_desks`, `desk_N_id/label`); each page = a desk folder next to it. Page changes can run ops via `@.apps/rpg-edit-hq/board/page_hooks.pdl` (`HOOK | page_change | <op under ops/+x> | args`). Template: `@.apps/df-planet`, `@.apps/huum` (smallest). See skill board-fast-driving section 10 for opening a window on a new book.
- The running desktop uses the INSTALLED `khtpm_core_render.exe`; renderer features added in the source (canvas_shape, px-fixed, keep-page, XPutImage src offsets) only appear after a full build + restart of the owner's bars (owner decision; never kill their taskbar manager).

## LOOK IN THE HOUSE FIRST (owner 2026-12-28: "always look in house first")
Before you design, name or build ANY tool, op, generator, asset pipeline or view, search the house for it. The owner's reaction when I did not: I built an emoji-sheet generator (and handed it to a free worker) while the house already had the in-house emoji pipeline (`emoji_gen_atlas` + `emoji_xtract` make `pieces/registry/emoji_assets/<HEX>/voxels_16.csv`; a board's `pieces/system/terrain_legend.txt` row `glyph|height|r|g|b|asset_hex|name|cjk` points a map glyph at it; `view_2d_style=emoji` draws it). I found that only after the owner said so.
Search in this order, and write what you found (or "searched X, Y, Z: none") in your first message of the task:
1. `02-architecture/FEATURE-INDEX-CHECK-BEFORE-BUILDING-2026-12-01.md` (what exists, where).
2. The tool banks: `harness_bank_op find bank <words>` (harnesses) and `tool_score_op` (jobs).
3. The code: `grep -rn "<noun>" --include=*.c --include=*.pdl --include=*.md` over `@.apps`, `&.widgits`, `&.hq-apps` AND the old project folders at the house root (`101.mutaclsym...`, `300.rpg-xyz`, `piececraft-xyz` hold earlier versions of many pipelines), skipping `xyzfs`, `sessions`, `instances`.
4. History: `git log --oneline -S'<word>' -- <path>` (a feature may have lost its key, not its code: the emoji view style kept its renderer code after its key was reassigned).
5. The doc index of the book (`16.game/00-INDEX.md`, the AGENTS.md route table).
Then REUSE the data format and the op; extend it (say what it cannot do, with a RAN probe) rather than build beside it. Only when nothing fits, build, and say which searches came back empty. Add what you learned to the feature index in the same commit.

## THE FAILURE LADDER (JB 2026-12-30: "it's important" - this is for every free-worker job)
1. **Free workers**, and **rotate machines** before giving up: a model that fails on one machine (Mac, jb desktop, Windows box) is tried on another; model names differ per machine. Never the laptop for heavy work.
2. Only when every free try on every machine has failed: **a Haiku subagent** writes it.
3. Only if Haiku fails too: **you** write it yourself.
The same script judge decides at every step. A failure is reported, never hidden. Prefer a reusable tool over a one-off.
(`oc_job_op` does this by itself: machines from `_shared-lib/oc_machines.pdl`, then Haiku, same judge. `OC_JOB_FALLBACK=off` stops the Haiku step.)
