---
name: cpu-footprint-hygiene
description: Use BEFORE and AFTER every live test, window launch, helper job or driving script. The dev machine is a stand-in for the average customer computer, so our own leftover processes are a product defect. The measure, the cleanup checklist (windows, engines, collab pollers, orphan engines) and the report line.
---

# CPU footprint hygiene (owner rule 2026-12-24)

The weak dev box is on purpose: its load is what a customer feels. A test that leaves windows, engines or pollers running burns the customer's quota and is OUR bug, never "the browser".

## Before a test
- Record the baseline: `top -b -n 2 -d 3 -w 160 | awk '/^top/{c++} c==2' | head -12` (the SECOND sample; one snapshot lies) and `uptime`.
- Record existing engine pids (`ps -eo pid,args | grep '[b]v_render_3d.+x --daemon'`) and window files, so you can diff after.

## After a test (every time, before saying done)
1. Close MY windows by exact pid (the window pid and its engine pid), never the owner's.
2. Stop helper infrastructure the job started when the job is done (colab room manager, `colab_watch_op`, background watchers, my `/tmp/mf/*.sh` loops), by exact pid.
3. Orphans: for each `bv_render_3d --daemon`, `readlink /proc/<pid>/cwd`; a path ending `(deleted)` is an orphan of a closed window: kill it.
4. Re-measure with the same two-sample top and report: idle %, load average, our top 3 processes.
5. Never use `pkill -f`; never `read -t` on /dev/zero; heavy work niced and one at a time (`03-pitfalls/CPU-OPTIMIZATION-PITFALLS.md`).

## Report line
"CPU: idle X %, load L on 8 cores; ours: <n> windows, <n> engines; stopped: <pids and why>."

## Admission gate (2026-12-24)
Before starting any NEW window or engine run `&.widgits/_shared-lib/ops/+x/cpu_admit_op.+x <house> check <who>` (exit 75 = refused, wait). Override ONLY for testing limits: `CPU_ADMIT_OVERRIDE="<reason>"`; it is logged. My tests must respect the gate too (a refused test is a finding, not an obstacle). See hq-cpu-safety section 13.

## Learned 2026-12-24 (what we know better now; measured, not guessed)
- **The measure is a tool now:** `&.widgits/_shared-lib/ops/+x/house_cpu_op.+x <house> [seconds]` (per program, percent of one core, TOTAL; counts ours only, never `claude`/`grok`, never itself; case `house_cpu`). Use it before and after every test. The owner's reading ("55") is in the same unit: percent of one core.
- **The numbers:** no window open about 6.5; ONE new window on the patched binaries about 17; two windows on the old binaries about 56. A window is the cost, so: ONE test window at a time, closed THE MOMENT its photos are taken (do not leave it open while thinking, reading or waiting for a helper); never two overlapping test scripts (a killed script leaves its window and engine behind).
- **Kill ONLY what my test started, by session (corrected 2026-12-24: the earlier "age and name" recipe is UNSAFE).** Killing every young `prisc`/`khtpm_*`/`renderer` process by name and age can hit the owner's own LyfeDesk shell children (LyfeDesk restarted itself about a minute after I ran it, cause not proven). Safe recipe: my script records the window pid and the engine session folder it opened (`/tmp/mf/ssf/win_<tag>.txt` holds window pid | session | package); after the test kill THAT window pid, the engine whose `readlink /proc/<pid>/cwd` contains THAT session folder, and the helpers whose cwd or command line contains that session folder, by exact pid. Engines of closed windows: `(deleted)` in the cwd. Never put the match pattern in the command line you are running (a `pids=...` command whose text contains the pattern killed its own shell, exit 144).
- **Not ours but it matters:** the agent CLIs (`claude`, `grok`) and the owner's `nautilus`, `firefox`, `chrome` show in `top`; say so, and do not count them in our footprint.
- **What cost the most (audit 2026-12-24, READ then fixed):** the board projector rebuilt the ui every second because the engine rewrites its frame and flag files per frame (fixed: size/content tracking, about 15 to 3.7 percent); the 60 Hz pal loops (about 6 percent for a window, NOT fixed: an idle sleep ramp is the next step); the 1 Hz resident-life clock (stopped for alpha/beta, still on for `interior`); the shared renderer's 1.6 MB frame upload (about 4 percent, NOT fixed: XShm).
- **The gate:** `cpu_admit_op` refuses a new window or engine when load per core is above 0.70 (hq-cpu-safety section 13). My own tests obey it; a refusal means wait, not override. Override is for testing the limit itself.

## Audit outcome 2026-12-24 (every line measured or marked)
- **Applied and measured:** projector skip gate (15 to 3.7 percent per window), renderer idle poll 80 ms and registry write-on-change (new window 1.9 percent and 61 wakeups a second, old binary 3.2 percent and 146), pal dispatch intervals 30 and 12, hud.txt write-on-change, life clock not started for alpha/beta, guard: one Chrome tab first and orphan engines reaped, admission gate for engines and windows.
- **Decided against (with the reason):** a pal idle-sleep ramp. The VM can do `sleep xN` (register, `prisc+x.c` OP_SLEEP) but the whole prize is about 1.5 points and it delays the FIRST key after idle by up to the ramp step; the owner already finds walking slow. The real fix is event-driven wakeups (inotify on the relay files), a larger change.
- **Not done:** ledger rotation (audit 7, changes chat cooldown memory), XShm frame upload (renderer, about 4 points per window), the 1 Hz people clock on the original `interior` desk (the owner's feature).
- **Windows already open keep the old binaries**: relaunch them to get the savings. A fix to an op or the engine reaches only NEW sessions.

## Added 2026-12-29
- Before a launch: `launch_cost_op <costs> check <name>` (measure new programs once). Watch loops use `file_wait_op`. No animation that rewrites a picture.
- A polling loop or an animated status dot can cost most of a core: measure with `house_cpu_op`.
- Count the agents already on a machine before adding one.

## Early warning and offload (JB 2026-12-30: "is there any way u can see that cpu and stop things before i say")
On 2026-12-30 the laptop (8 cores) hit load 14 and `cpu_guard` closed the owner's Chrome. My part: a compile-and-test run started on top of the helper loops' compiles and a NAS copy.
1. **Arm a watch at the start of a work session** (Monitor, re-armed when it expires): print one line when load1 goes above 6 (the guard acts much later). On a line: stop MY OWN jobs first (TaskStop, exact ids), then look at what is left. Never stop the owner's programs or a living loop without his word.
2. **Never build or run a harness suite on the laptop** while helpers run. Send it to another machine:
   - `jbro8@10.0.0.16` (the Windows box, "jbwin32"): `ssh ... 'wsl -d Ubuntu-24.04 -- bash -lc "..."'` = Linux, 12 cores, gcc and git. Clone into /tmp inside WSL; do not touch `Desktop\github` (a Windows agent works there).
   - `jb@10.0.0.187` (4 cores, often busy with the king).
   - `debil@10.0.0.16` is gone: that address is now the Windows box.
3. A watch only works while a session is running. A guard that pauses OUR jobs at load 6, before closing the owner's apps, is **not built**.
