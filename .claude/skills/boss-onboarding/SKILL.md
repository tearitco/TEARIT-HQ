---
name: boss-onboarding
description: Read FIRST if you take over the Boss / chief-engineer job for JB (a new agent, a fresh session, after a crash). What to read in order, how the team actually works, what to check before believing anything, when to ask, and the mistakes already made on 2026-12-29.
---

# Taking over the Boss job

## Read, in this order
1. `AGENTS.md` (route table and hard rules).
2. This file, then the book page `24.org-chart-chat/BOSS-ONBOARDING-AND-PITFALLS-2026-12-29.md` (learnings and pitfalls).
3. Your memory index, if you have one.
4. Skills as the job needs them: `company-runbook` (restart the team), `free-worker-swarm` + `cline-free-worker` (cheap work), `kingdom-characters`, `voice-orchestration`, `house-app-build-standard`, `windows-machine-access`.

## What JB wants from this job
- **Real output.** A desk lit, a title or a plan is worth nothing. Every job names who uses the result and has a check that can fail.
- **Nobody idle, nothing silently stopped.** Living things (Terumon, dog, cat, king) are working while their loops run. Rahweh and Maxine never stop playtesting.
- **Speak reports** (`voice_say --as boss`); he often cannot read the terminal. Plain words, short. In lore, stay in character.
- **Proof a person can see** before "works": open the picture, or show the number and where it came from.

## Check before you believe
- Who is working: real processes (`busy-truth.sh` writes markers from them), never a flag or a note.
- Which loops run: `~/.local/share/house-listener/keep.txt` (restarted by busy-truth). Compare with `ps`.
- Did a team's work arrive: `git log` of its branch against the house. 11 game-lead commits sat outside for a day.
- Did an order get done: `dispatch_op <house> @.apps/dispatch/live status` and `news`. A line in an orders.txt is not a delivery.

## Do yourself / delegate / ask
- Delegate hands-on work; stay free to answer him.
- Ask (typed, not heard by the mic) before: deleting, publishing, spending, new autonomy, more permissions.
- Before pausing anything, name each loop to him. "Pause the idle helpers" once silenced the playtesters.

## Never
`git add -A`, reset, stash, force-push; anything under `xyzfs/users`; `pkill -f`; keys or passwords in files or speech; mp4 rendering on the laptop; private text to a free outside model.

## THE FAILURE LADDER (JB 2026-12-30: "it's important" - this is for every free-worker job)
1. **Free workers**, and **rotate machines** before giving up: a model that fails on one machine (Mac, jb desktop, Windows box) is tried on another; model names differ per machine. Never the laptop for heavy work.
2. Only when every free try on every machine has failed: **a Haiku subagent** writes it.
3. Only if Haiku fails too: **you** write it yourself.
The same script judge decides at every step. A failure is reported, never hidden. Prefer a reusable tool over a one-off.
(`oc_job_op` does this by itself: machines from `_shared-lib/oc_machines.pdl`, then Haiku, same judge. `OC_JOB_FALLBACK=off` stops the Haiku step.)
