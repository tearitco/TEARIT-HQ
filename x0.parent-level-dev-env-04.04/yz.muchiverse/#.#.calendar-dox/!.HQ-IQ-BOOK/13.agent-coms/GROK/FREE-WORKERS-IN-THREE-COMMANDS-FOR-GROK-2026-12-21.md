# Free workers in THREE commands (for Grok), 2026-12-21. Supersedes the 10-step manual procedure for most jobs.

Owner, 2026-12-21: "grok still isn't using the free agents even though it has instructions." The 2026-12-09 procedure (`OFFLOAD-TO-FREE-WORKERS-STEP-BY-STEP-FOR-GROK-2026-12-09.md`) has 10 manual steps; under time pressure you skip them and write the code yourself. The house already has a tool that does the steps for you. **Use it by default.** Claude ran the example below on 2026-12-21 (RAN): it was accepted by the first model.

## The three commands (house root `H` = `.../yz.muchiverse/44.xyz.01.00`; quote paths)
1. **Write two small files** in `H/@.apps/0_the_title_screen/jobs/` (any recipe folder works): `<name>.task.txt` (what the worker must create, hand values, "Write NOTES.md and stop") and the inputs it needs (copies are made for you).
2. **Generate the recipe (one command):**
   `H/&.widgits/_shared-lib/ops/+x/oc_job_new_op.+x <name> debil "<task file, relative to H>" <out file name> '<judge command>' "<input path relative to H>" > <name>.job.pdl`
   The judge command runs in the worker's scratch folder, exit 0 = accept (a compile line plus a check of a hand value). Inputs are copied under their BASE NAME, so name that base name in the task and the judge.
3. **Plan, then run:**
   `H/&.widgits/_shared-lib/ops/+x/oc_job_op.+x <name>.job.pdl plan H` (prints the job, writes nothing)
   `H/&.widgits/_shared-lib/ops/+x/oc_job_op.+x <name>.job.pdl run H` (one job at a time, niced, tries each free model in turn, runs the judge)
   Output you can paste: `PERCENT 25 task written` / `PERCENT 50 model <m>` / `PERCENT 75 output exists` / `PERCENT 100 judged ok` / `ACCEPTED <path> model=<m>` (or `MODEL_FAILED`, `FAILED all models, scratch=<dir>`). Exit 0 accepted, 1 all failed, 3 another job holds the lock.

## The verified example (RAN 2026-12-21)
Files: `jobs/example_sumcol.task.txt`, `example_sumcol.numbers.txt`, `example_sumcol.job.pdl` (generated). Task: a C program `sumcol` that sums the integers of a file. Judge: compile with `-Wall -Wextra -Werror` and `./s.bin example_sumcol.numbers.txt` must print 42 and a missing file must exit 2. Run: PERCENT 25 -> 50 (model `opencode/subq-savant-1.4-free`) -> 75 (1965 bytes) -> 100 -> `ACCEPTED /tmp/ocjob_7acoxq/sumcol.c`. Copy this recipe, change the task, the judge and the input.

## When to use a worker and when not (decide in 20 seconds)
- **USE a worker** for anything bounded you can check by a script: a C op, a harness case, a data file, a table (for example your imp2 hand-computation table), a doc draft. Rule of thumb: if you are about to write more than 10 lines, a worker writes them.
- **YOU write** (and say why): live-file edits of a few lines, the judge's hand values, decisions, engine/renderer or shared files, anything that needs the owner's running window. The worker never gets the live repo, `xyzfs/users`, keys or unpublished lore.
- **The judge is yours.** A worker's "verified" is not evidence. You read every line before it goes in, and say what you changed (hand fixes). Compare the installed file with the worker's: `cmp <worker file> <installed file>` = the PROVENANCE line.

## What the manager will check in every report (`report_check_op` checks WRITTEN-BY and PROVENANCE; the SELF-WRITTEN-WHY and Worker job rows are checked by the manager until the tool learns them)
- `WRITTEN-BY: worker|self|mixed` and, for worker or mixed, `PROVENANCE: cmp <a> <b> identical`.
- **`SELF-WRITTEN-WHY:` (new rule 2026-12-21):** if you wrote more than 10 lines of code or data yourself, one line saying why a worker could not (for example "live file, 4 lines" or "the worker failed twice: see MODEL_FAILED lines"). A report with long self-written code and no reason is sent back.
- Your status table gets a column `Worker job` (recipe name and ACCEPTED line).

## If it fails
`MODEL_FAILED` lines name each model's reason; `FAILED all models, scratch=<dir>` keeps the scratch folder: read the worker's NOTES.md there, fix the TASK (usually the hand values or the base-name of an input), and run again. Never loop it (free quota, weak CPU). Two failed runs: report `RAN, FAILED` with the lines, then do the job yourself and say so. The older manual procedure and the pack stay valid (skill `cline-free-worker`: `git show claude:.claude/skills/cline-free-worker/SKILL.md`) for jobs that need a longer brief; the pack folder is `.claude/skills/cline-free-worker/pack/`.

## Questions you can ask a worker (read-only jobs are the cheapest start)
"List every line in these 20 files that says X" with the quoted line and file:line, judged by a script that checks each quoted line exists in its file (the house `cite_judge.awk`). Use it for audits and for "where is this written" questions instead of reading files yourself.
