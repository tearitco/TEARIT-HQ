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
