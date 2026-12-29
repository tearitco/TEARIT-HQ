---
name: windows-machine-access
description: Use BEFORE connecting to, testing on, or handing work to the owner's Windows machine (windell, jbro8@10.0.0.16): how to ssh in, its shell quirks, what is installed, where the repo lives, who else is working there, the host-key history, and the onboarding prompt for the Windows Claude. Facts RAN 2026-12-24.
---

# The Windows machine (RAN 2026-12-24)

- **Address and login:** `jbro8@10.0.0.16` (hostname `windell`, also `windell.local` by mDNS). Key login works (`ssh -o BatchMode=yes jbro8@10.0.0.16 '<cmd>'`). Windows 10.0.26300. The password is in the owner's own note only: never write it anywhere.
- **The shell is cmd.exe:** chain commands with `&` (not `;`), use `%d` loops, `dir /b`, `where`, `find /c /v ""`. Quote paths with `"`. Give long `dir /s` searches a `timeout` (one search ran into the background).
- **Installed:** git (`C:\Program Files\Git\cmd\git.exe`), MinGW-w64 gcc (`C:\msys64\mingw64\bin\gcc.exe`). NOT on PATH: 7z (find it or ask). Home folder has `.claude`, `.gemini`, `.grok`, `.ollama`, `.qwen`, `.vscode`, and `parity\` (an OLD chain-compatibility test: tear_chain_op.exe, chain.js; not the house).
- **The house repo is on the Desktop: `Desktop\github\...`** (owner 2026-12-24). A Claude (Opus) works in it: do not edit, build, pull or run anything in that checkout while it works; read-only looks only, and ask the owner first.
- **Branch:** the Windows branch is `opencode-win32`. On 2026-12-24 it was fast-forwarded to `claude` (a strict ancestor, no own commits), so nothing was merged by hand. Check `git rev-list --left-right --count claude...origin/opencode-win32` before pushing to it again: if Windows commits exist there, do NOT push `claude:opencode-win32` (it would be rejected, never force it).
- **Host key history:** the key at 10.0.0.16 changed (the address was debil's, then Windows, then changed again). On 2026-12-24 the owner said "i trust it": I removed the old `known_hosts` record (`ssh-keygen -R`) and accepted the new one (`StrictHostKeyChecking=accept-new`, that one host only). Current ED25519 `SHA256:Zu5/Pzon2M2O8XQnvzwkMsYLi+QQ0uXe0gvXhzlR1Ug`. It was NOT compared with the machine's own key file (`ssh-keygen -lf C:\ProgramData\ssh\ssh_host_ed25519_key.pub`). If the warning returns, ask the owner again; never set StrictHostKeyChecking=no globally.
- **Onboarding prompt for the Windows Claude:** book `07-install-and-ship/windows-mac/WINDOWS-CLAUDE-ONBOARDING-PROMPT-2026-12-24.md` (copy in XO dec-24). The talk channel is `13.agent-coms/WINDOWS/` (status files, build table).
- **Port facts:** `09-appendix/WINDOWS-TASKBAR-PORT.md`, parity to-do `02-architecture/WINDOWS-PARITY-DEBT-FOR-LINUX-FEATURES-2026-12-23.md`. Rule: never `#ifdef _WIN32` in the canonical renderer; the fix goes in `ops/win-compat/`.
- **Purpose of the machine (owner):** prove tutorials, films and the whole house work for a Windows user. A Linux harness pass proves nothing about Windows.
- **Safety:** read-only commands unless the owner asks; one command at a time; never run a build or a launcher there while the Windows Claude is working in the same checkout.

## Look at and click the Windows screen over ssh (RAN 2026-12-29)
- ssh has no desktop, so run the script in the logged-in session through a one-time task: `schtasks /create /tn X /tr "powershell -NoProfile -ExecutionPolicy RemoteSigned -WindowStyle Hidden -File <script>" /sc once /st 23:59 /it /f`, then `/run`, wait a few seconds, `/delete`. Put those lines in a `.bat` (the `/st` warning is harmless).
- Scripts used live outside the repo in `%USERPROFILE%\selah\tools`: `shot.bat` (writes `selah\shots\latest.png`) and `act.bat` (runs `act.txt`: `click X Y`, `type TEXT`, `enter`, `wait N`, then captures).
- Call `SetProcessDPIAware()` first, else coordinates and pictures are scaled. Capture with `CopyFromScreen` of `VirtualScreen`; click with `SetCursorPos` + `mouse_event`; type with `SendKeys` (plain text only).
- Rule: capture, OPEN it, then act; capture again and OPEN it. Never click a position you have not just seen.
- Another Claude (desktop app) may be working there. The owner allowed (2026-12-29, typed) the Boss and Selah to click **Allow** on its computer-use / screen-takeover box; never on Windows security or admin prompts. While it says it has the screen, keep hands off and open no windows.
- Close our own test windows afterwards: they cover its work and the reference game.
- A box that says **Full access** (change or delete files, up to 24 hours) is bigger than screen takeover: do not click it on the general permission; tell the owner what it says and get his typed yes for that box.
