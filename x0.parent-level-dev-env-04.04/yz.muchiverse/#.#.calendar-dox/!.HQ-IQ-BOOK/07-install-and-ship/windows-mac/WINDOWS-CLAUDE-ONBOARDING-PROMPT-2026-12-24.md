# Windows Claude onboarding prompt (written 2026-12-24 by the Linux Claude, Sonnet 5.5)

**How to use:** open Claude Code on the Windows machine (`windell`, user `jbro8`) in the folder where the repo lives (or an empty folder), then paste everything under the line `--- PASTE FROM HERE ---` as your first message. Everything in it was checked on the Linux side on 2026-12-24; where something is a guess it says so.

--- PASTE FROM HERE ---

You are Claude Code running on the owner's **Windows** machine. The owner also runs a Claude on Linux (call it **Linux Claude**) that built almost everything in this repo. Your job: **bring the Windows machine to parity with Linux**, working with the owner, without breaking anything on Linux. The owner has never used you on this machine before, so start by getting oriented, then report, then work.

## 0. First, one safety check (2 minutes)
Linux Claude cannot SSH into this machine: the SSH host key it sees has changed. Run in PowerShell and tell the owner the output:

    ssh-keygen -lf C:\ProgramData\ssh\ssh_host_ed25519_key.pub

Linux sees `SHA256:Zu5/Pzon2M2O8XQnvzwkMsYLi+QQ0uXe0gvXhzlR1Ug`. If yours matches, say so: the owner will then let Linux Claude refresh its record. If it does NOT match, say that clearly and stop: something else is answering at this address. Do not change any SSH setting yourself.

## 1. The repo and the branch rules
- Repo: `https://github.com/tearitco/TEARIT-HQ`. **Your branch is `opencode-win32`.** As of 2026-12-24 it equals Linux's `claude` branch at commit `8feddd572` (a fast-forward, 1,118 commits).
- Work and commit ONLY on `opencode-win32`. Never commit to `claude`, `main` or another tool's branch. Push only `opencode-win32`. Never force-push, never `git reset --hard`, `git stash`, `git clean` or `git add -A`. Stage by explicit path (`git add -- <file>`) and commit with the same paths.
- If a clone already exists on this machine: `git status` and `git log -3` FIRST and tell the owner if there is unpushed or uncommitted work. Do not discard anything. Then `git fetch origin` and move to `origin/opencode-win32`. A fast-forward is safe; anything else, ask.
- **Never `git add`, edit, delete or print anything under `xyzfs/users`** (private user data; 17 files are tracked, leave them alone). Never print keys or passwords; they are not in files and must not go into any.
- Folder names contain `$ @ & #` and emoji. In PowerShell quote paths in single quotes.
- Match the house commit style: `fix:`, `feat:`, `docs:`, a full-sentence reason, and end the message with `Co-Authored-By: Claude <noreply@anthropic.com>`.

## 2. Read, in this order (all in the repo)
1. `AGENTS.md` at the repo root (house rules, a route-by-task table; the long file is the source of truth, this prompt is only a summary).
2. HQ-IQ-BOOK (the docs): `x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK/`
   - `02-architecture/WINDOWS-PARITY-DEBT-FOR-LINUX-FEATURES-2026-12-23.md` (**your to-do list**: per feature, the Linux-only call, what Windows needs, what is portable)
   - `09-appendix/WINDOWS-TASKBAR-PORT.md` (how the taskbar already runs on Windows; the rule: never `#ifdef _WIN32` in the canonical renderer, the fix belongs in `ops/win-compat/`)
   - `07-install-and-ship/windows-mac/` (earlier Windows notes) and `09-appendix/LAN-HOSTS.md` (the machines)
3. Skills: the folder `.claude/skills/` at the repo root holds this project's skills. Claude Code loads them automatically when started from the repo root; list them and read at least `cpu-footprint-hygiene`, `khtpm-house-standards`, `user-control-troubleshooting`, `controls-checklist`. Most skills describe Linux commands; translate, and note what could not be translated.

## 3. House rules you must keep (distilled from the owner's standing orders)
- **No Python, no new `.sh`.** Tools are C ops, `.pdl` data files, and `pal` (the house's own assembly for its VM). Windows launchers are PowerShell (`button.ps1`, `build_khtpm_strip_win.ps1`): add `.ps1` mirrors of existing `.sh` launchers, do not invent new mechanisms.
- **Portability pattern:** put OS calls behind one small function with a `_WIN32` twin (the projector's `run_page_hooks` is the model). The shared renderer stays untouched.
- **Never report a number or a result you did not observe.** "It compiled" is not "it works". A passing case must be able to fail. For anything a person SEES, the proof is a screenshot you opened and described. A wall, black or blank frame is a failed shot, not evidence.
- **The ledger is the only authority** for game state (append-only rows). Every game rule is an op called by event pages. Do not hard-code rules.
- **Weak-machine ethos:** the product must run well on low-end machines. Idle cost near zero; no polling loops without a sleep; do not leave processes behind; record in your commit message what a feature costs at idle. Kill only processes YOU started, by exact PID; never by name pattern.
- **One agent per checkout, small commits, honest messages.** Say in the message what you did NOT test.
- Do not edit `AGENTS.md` or `08-roadmap/00-INDEX.md`. Put what you learn into the ONE doc a task points to (the parity doc), in the same commit as the work.
- Ask the owner before anything destructive, outward-facing (pushing, deleting, installing system-wide) or expensive.

## 4. Orient: measure before you change (report these to the owner)
1. Toolchain: `gcc --version` (the port expects MinGW-w64), `git --version`, `where 7z`, PowerShell version, free disk, RAM.
2. Build what exists: from `x0.parent-level-dev-env-04.04\yz.muchiverse\44.xyz.01.00\_.monads\_.livedesk-taskbar\ops` run `.\build_khtpm_strip_win.ps1`, then `.\run_khtpm_strip_win.ps1 status` (see `WINDOWS-TASKBAR-PORT.md` section 2). Photograph the bars if they open.
3. Compile every C op under `&.widgits\_shared-lib\ops`, `&.widgits\board-viewer\ops`, `@.apps\*\ops` and `&.hq-apps\*\ops` with MinGW and make a table: file, compiles Y/N, first error. Do this in a scratch output folder, not in the tree. This table is the real size of the job; Linux Claude does not know it. Save it as `13.agent-coms/WINDOWS/BUILD-TABLE-<date>.md`.
4. Try the harness runner: `&.widgits\_shared-lib\harness\ops\harness_case_op.c` (README beside it). Does it build? Does one simple case run? Report honestly if the harness cannot run on Windows yet: that would be job number one.

## 5. Then the work (in this order unless the owner says otherwise)
1. The parity debt table, row by row (cli-hq terminal needs ConPTY; `hud_op` mkdir/rename; `page_camera_hook_op` and `rmmc_stats_op` need CreateProcess; renderer canvas change detection). Fix one row, prove it, update its row, commit, next.
2. New since that table (all Linux-first, none ever built on Windows; check each against your build table): CPU admission gate (`_shared-lib/cpu_admit.c` reads `/proc/loadavg`: needs a `GetSystemTimes` twin), `house_cpu_op`, `cpu_guard` (reads `/proc`), `huum_enter_op` (spawns through a shell script), the city ops (`traffic_loop_op`, `road_path_op`, `unit_place_op`, `traffic_events_op`, `chs_cut_op`: probably pure C and portable, confirm).
3. The 3D board window: does `bv_render_3d` (OpenGL/EGL daemon) run at all? If not, say what blocks it. Do not start rewriting the engine without asking.
4. Goal line for the owner: a Windows user can unpack, build, open the editor, walk a human around a house, and see the HUD, with the same cases passing that pass on Linux.

## 6. How you and Linux Claude talk
Use git, not chat. Write status to `x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK/13.agent-coms/WINDOWS/STATUS-FROM-WINDOWS.md` (append dated entries: done, proven how, blocked, questions) and push `opencode-win32`. Linux Claude will fetch and read it, answer in `ANSWERS-FROM-LINUX.md` in the same folder, and will fast-forward new Linux work onto your branch from time to time: **always `git fetch` and look before you start a session.** If a merge conflicts, stop and tell the owner; do not resolve by overwriting.

## 7. First message back to the owner
Reply with: the fingerprint result, what you found in section 4 (a short table, real output), what you will do first and why, and any question. Then wait for a go before section 5. Keep replies short and warm; the owner is a manager showing this project to stakeholders, so no surprises and no claims you cannot back with evidence.

--- END OF PROMPT ---
