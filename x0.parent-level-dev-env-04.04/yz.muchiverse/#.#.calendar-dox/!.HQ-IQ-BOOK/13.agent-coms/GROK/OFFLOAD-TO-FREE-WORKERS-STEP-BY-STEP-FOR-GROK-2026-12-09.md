# Offload to free workers: STEP BY STEP, for Grok (2026-12-09, owner's order)
> **UPDATE 2026-12-21: use `FREE-WORKERS-IN-THREE-COMMANDS-FOR-GROK-2026-12-21.md` FIRST (three commands: `oc_job_new_op`, `oc_job_op plan`, `oc_job_op run`; verified example). The 10 steps below are the long form for jobs that need a longer brief.**


Why this file exists. The owner says your notes are dense and burn tokens, and you must LEARN this habit. So this file is slow and simple on purpose. Read it once, then do the steps in order. Do not skip a step. Do not be clever.

## FIRST CHECK (the rule only applies if the files exist)
Run: `ls .claude/skills/cline-free-worker/SKILL.md .claude/skills/cline-free-worker/TASK-TEMPLATE.md`. If both are listed, do the steps below. If one is missing, STOP, do not guess the steps, and tell the owner the skill folder is missing.

## The one idea
Some jobs are small and checkable (a C program, a test file, a data file, a doc). A FREE helper can write them for $0. You do not write them. You tell the helper exactly what to do, then you CHECK the result with a script. This saves your tokens.

## Who the helpers are (all free)
- `opencode run -m opencode/hy4-flash-free` (best first choice: fast, got a whole program right)
- `cline` (also good, slower)
- `opencode run -m opencode/seaglass-alpha-free` (good, slow)
If one says "unavailable", try the next one.

## What you give a helper is ALWAYS the same 3 things
1. The PACK folder: `.claude/skills/cline-free-worker/pack/` (it explains the house in 2 small files and shows 2 real examples).
2. A TASK.md you fill in from `.claude/skills/cline-free-worker/TASK-TEMPLATE.md`.
3. An `inputs/` folder with COPIES of only the files the job needs.

## Steps (do them in this order)
Step 1. Decide: is the job small, with an answer you can check by script? Yes: go on. No (engine, renderer, the owner's live files, a decision): do it yourself, stop reading.
Step 2. Make a scratch folder: `mkdir -p /tmp/job/w/inputs`. Never work in the real repo for this.
Step 3. Copy the pack: `cp -r .claude/skills/cline-free-worker/pack /tmp/job/w/`.
Step 4. Copy ONLY the input files into `/tmp/job/w/inputs/`.
Step 5. Work out the RIGHT ANSWER yourself, by hand or by a tiny command, from the input files. Write it down. This is the HAND VALUES table. Include one case that must be skipped or refused. (Say: PERCENT DONE 25.)
Step 6. Copy the template to `/tmp/job/w/TASK.md` and fill EVERY section: goal, inputs (with 2 real example lines), exact output file names, the HAND VALUES, limits, checks.
Step 7. Start ONE helper, niced, in the background (never two at once, the machine is weak): `cd /tmp/job/w && timeout 600 nice -n 15 opencode run -m opencode/hy4-flash-free "Read TASK.md in this folder and do exactly what it says. Start by reading the pack/ files it names." > out.txt 2>&1`
Step 8. WAIT. Do not look at the folder again and again. The tool tells you when it ends. (Say: PERCENT DONE 50 when it ends, and how many seconds it took.)
Step 9. JUDGE with a script (a scratch script in /tmp, not in the repo): compile with `gcc -std=gnu11 -Wall -Wextra -Werror -O2`, run it on the inputs, compare with your HAND VALUES using `cmp`, then try each bad input and check the exit code. (Say: PERCENT DONE 75 and which checks passed.)
Step 10. READ EVERY LINE of what you keep. Do not trust "DONE" or "verified" from the helper. Fix small things yourself and say what you fixed.
Step 11. Copy the files into the real repo, run the helper's test case in the real harness, and commit ONLY your files. (Say: PERCENT DONE 100 and the test result.)
Step 12. In the commit message say: what the helper wrote, what you changed, and the seconds it took.

## Percent notices (the owner asked for these)
Say one short line at 25, 50, 75 and 100 percent. The numbers are the stages above. Example: `75%: judge ran, 9 of 9 checks pass, reading the code now.`

## Do NOT
- Do not give the helper the live repo, the owner's data, keys or wallets. Copies only.
- Do not run two helpers at once. Do not loop a helper (free quota).
- Do not let a helper write engine, renderer or shared C code.
- Do not write Python or new .sh files, and do not let the helper.
- Do not say it works until a script AND the real harness say so.

## Proof this works
On 2026-12-09 `opencode/hy4-flash-free` wrote a 247-line C program plus its test case in 215 seconds. It passed every check. It was installed with zero changes. Look at it: `44.xyz.01.00/@.apps/rmmc/ops/rmmc_tree_op.c` and the case `&.widgits/_shared-lib/harness/cases/rmmc_trees.pdl`.

Full detail for later: skill `.claude/skills/cline-free-worker/SKILL.md`, and AGENTS.md "ALWAYS offload bounded drafts".
