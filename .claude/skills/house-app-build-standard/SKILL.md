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
