---
name: free-worker-swarm
description: Use when you should keep many free model workers busy at once (Zurg and zurg-aide, the max swarm manager): how to split work into small checkable jobs, run them in parallel without overloading a machine, judge every result, and report honestly. Read cline-free-worker first for how to run one worker safely.
---
# Free worker swarm (JB, 2026-12-29: "no idle free workers, swarm ur skeleton hordes"; zurg-aide is the max swarm manager)

1. **Queue first.** Keep at least twice as many ready jobs as running workers: blind test rows from a writer who has not seen yours, drafts, harness cases, docs, data rows. Each job: one folder, one TASK.md with hand values, one output file, a script judge.
2. **Fill every slot.** When one finishes, judge it and start the next. A worker waiting while the queue has work is the failure to report.
3. **Capacity.** The model call is remote; the judging and builds are local. Check load before adding: above 5 on a 4-core machine, move workers to the Mac or wait. One heavy build or test at a time, niced. Never the laptop.
4. **Only public repo material** goes to a free worker: never user data (`xyzfs`), keys, wallets, passwords or unpublished story.
5. **Judge, then read.** The script passes or fails; read what you keep; a worker's "verified" is not evidence. Prefer a free worker over Haiku.
6. **Never loop into the quota.** A refusal or empty answer: note it, switch worker, do not retry in a tight loop.
7. **Show it.** Each helper on the org chart while it works; report: jobs run, passed, failed, what is queued.

## The manager is a free worker too (JB, 2026-12-29: "a beautiful thing, ur pride and prize")
Zurg-aide is meant to be a free model that runs the queue: picks the next job, hands it to a free worker, runs the script judge, files pass or fail, starts the next. Zurg owns the job list and the judges and reads what is kept. The manager never decides pass or fail by opinion, never edits a judge or its own rules, and gets no extra permissions. Status: to be built and shown running; until then say so.

## THE FAILURE LADDER (JB 2026-12-30: "it's important" - this is for every free-worker job)
1. **Free workers**, and **rotate machines** before giving up: a model that fails on one machine (Mac, jb desktop, Windows box) is tried on another; model names differ per machine. Never the laptop for heavy work.
2. Only when every free try on every machine has failed: **a Haiku subagent** writes it.
3. Only if Haiku fails too: **you** write it yourself.
The same script judge decides at every step. A failure is reported, never hidden. Prefer a reusable tool over a one-off.
(`oc_job_op` does this by itself: machines from `_shared-lib/oc_machines.pdl`, then Haiku, same judge. `OC_JOB_FALLBACK=off` stops the Haiku step.)
