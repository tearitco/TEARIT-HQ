# cline_kit/prompts: briefs that WORKED (each is a TASK.txt for cline_job_op; edit the ids and rules, keep the shape)
Saved 2026-12-08 (owner: "save prompts and harnesses that work"). A prompt is listed here only after a run passed its judge AND I read the output.

| File | Job type | What it asks | Result |
|---|---|---|---|
| `concept_rows.TASK.txt` | `concept` | 7 named CONCEPT rows (id, parent, a true sentence, status PLAN), parents fixed in the brief | see the ledger `#.desktop/cline_scores.txt` for the pass; judge PASS both attempts; the shape check failed only because I left a log in the job folder (below). Read by me: the worker pasted "trading force for distance" on every row, false for the four that are measurements (arms, ramp angle, thread pitch): removed |
| (cloud kinds) | `kinds` | the ten cloud KIND rows with ranges | first attempt FAILED the row-shape rule, one repair round passed; the brief is in git history of `clouds_kinds.pdl` (b52cc84f3) |

## How to run (the recipe that works)
1. Job folder `/tmp/<job>/` holds ONLY: the input copies, `TASK.txt`, and what the worker writes. **Never put the log, run script or notes in it**: the runner fails a job on a stray file (`FAIL no stray file log.txt`, 2026-12-08, cost one free repair round).
2. `cline_job_op /tmp/<job> --rules cline_kit/RULES.md --inputs a --outputs b --judge <kinds|concept> --judge-args "..." --repair 1 --ledger '<house>/#.desktop/cline_scores.txt' --type <id> > /tmp/<job>.log 2>&1` (log OUTSIDE the folder), with `run_in_background`; never poll or spin.
3. The brief names the exact ids, the allowed parents and the status, so the judge can be strict; give true science in the brief (the worker invents less); tell it "nothing else, no comments, no blank lines, no code fence".
4. Read every line yourself; change only what is false; say in the commit what the worker drafted and what you changed.
