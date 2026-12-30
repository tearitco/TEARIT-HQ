---
name: company-runbook
description: Restart or health-check JB's "company" of agents (house, Boss, voice window, Luna, Selah, Lucky, the game lead, Q0 and Selah shifts). Use after a reboot or crash, when a team or voice seems down, or when asked who does what or where reports are.
---
# Company runbook

Full page (commands, checks, roles, reports, open ASKs): book chapter `24.org-chart-chat/COMPANY-SAVE-STATE-2026-12-28.md`. Read it before acting; it is a snapshot, so trust the scripts over the page.

Every desk at once (chart, models, start/stop, voices, skills, load warnings): `24.org-chart-chat/MAXIMUM-SETUP-2026-12-29.md`. That is the MAXIMUM setup, not the usual one; the usual one is Boss + one helper.

## Restart order after a reboot
0. Mac and Windows logged in to their own screens; jb desktop on.
1. House: `HQ:jb` desktop icon.
2. Boss: `claude -c` in the folder above the house.
3. Voice window: `voice_ear.+x open`, only if no ear is running (turns the microphone on).
4. `luna.sh` and `selah.sh`, after the window is open.
5. Lucky, in a house terminal tab.
6. Shifts `lead-mac.sh`, `q-shift.sh`, `selah-shift.sh`. **Check the far machine first**: the lock is local, so a second run can start over a live one.

Check each step before the next (section 5 of the page is one paste that shows what is up).

## Careful
- Private data (`~/.local/share/house-listener`: what was heard, request log) and `xyzfs/users`, keys, passwords: do not read or copy.
- No push, publish, delete or new permission without JB's typed yes.
- Write machines by role, not by address: the book goes into git.

## Additions 2026-12-29
- Luna: memory, skills and read-only research (`luna-mind.sh` beside `luna.sh`); heads the AI division and sends `ORDER:` lines to her team (`luna-order.sh`, log `luna/orders.log`; undo by removing that file). All in the listener folder, not the repo.
- Zurg speaks with one voice, `zurg`.
- Attrition router target agreed by the owner: voice-room chores; developer bank stays separate.
- Windows screen: see the windows-machine-access skill. View every capture; compare Windows and Linux looks.
- **Laptop load rule (2026-12-29, after the guard killed a helper and Chrome):** the laptop only listens, speaks and directs. AI helpers, builds and renders go to the Mac or jb; `worker.sh` refuses when load is over 2.5. Before any launch read `uptime`. One film or compile per machine at a time. The guard log `&.hq-apps/proc-mon/state/cpu_guard.log` says what it ended.

## Added 2026-12-29
- Chart: `org_op pin <id>` keeps a name, rank and place through any script re-hire; `unlink` removes a temporary dotted line. Re-hiring resets the busy mark: set it again.
- Restarts and idle teams: the duckling watcher (workers/duckling-watch.sh); Lucky holds bench, proof check, stall rule, job queue, merit reward.
- Teams added: playtesters (Rahweh, Maxine, QLU), SR-CLONE with JR-PIP, LT Ember, GEN Orion, Lloyd the cat.

## Living things are not idle helpers (JB 2026-12-29: "dont do that again")
"Pause the idle helpers" never includes: the pet loop (the Terumon and the dog live there; it also wakes the king and the archive), pet events, Lloyd the cat, the king's watch, or a shift whose people still have work (clone and clown). The Terumon and the dog are free and living, not idle.
- Pause only with `~/.local/share/house-listener/pause-helpers.sh name...`: names in `protected.txt` are refused with a warning. Never kill a loop by hand to pause it.
- Reloading the pet loop: confirm it came back (`ps`). On 2026-12-29 it was killed for a reload and stayed down for an hour, unnoticed. Lloyd now wakes it and logs a WARNING in `guard.log`.
- Before pausing anything, check whether it has a job in hand.
