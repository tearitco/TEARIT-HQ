# cline_kit/prompts: briefs that WORKED (each is a TASK.txt for cline_job_op; edit the ids and rules, keep the shape)
Saved 2026-12-08 (owner: "save prompts and harnesses that work"). A prompt is listed here only after a run passed its judge AND I read the output.

| File | Job type | What it asks | Result |
|---|---|---|---|
| `concept_rows.TASK.txt` | `concept` | 7 named CONCEPT rows (id, parent, a true sentence, status PLAN), parents fixed in the brief | see the ledger `#.desktop/cline_scores.txt` for the pass; judge PASS both attempts; the shape check failed only because I left a log in the job folder (below). Read by me: the worker pasted "trading force for distance" on every row, false for the four that are measurements (arms, ramp angle, thread pitch): removed |
| `gym_lessons.TASK.txt` + `.FACTS.txt` | `lessons` | five simple-machine lessons (STEP and LINE rows, English and Japanese) from a FACTS file | RAN; the worker invented verbs and ops that do not exist (fixed by me, see below); no judge yet |
| (cloud kinds) | `kinds` | the ten cloud KIND rows with ranges | first attempt FAILED the row-shape rule, one repair round passed; the brief is in git history of `clouds_kinds.pdl` (b52cc84f3) |

## How to run (the recipe that works)
1. Job folder `/tmp/<job>/` holds ONLY: the input copies, `TASK.txt`, and what the worker writes. **Never put the log, run script or notes in it**: the runner fails a job on a stray file (`FAIL no stray file log.txt`, 2026-12-08, cost one free repair round).
2. `cline_job_op /tmp/<job> --rules cline_kit/RULES.md --inputs a --outputs b --judge <kinds|concept> --judge-args "..." --repair 1 --ledger '<house>/#.desktop/cline_scores.txt' --type <id> > /tmp/<job>.log 2>&1` (log OUTSIDE the folder), with `run_in_background`; never poll or spin.
3. The brief names the exact ids, the allowed parents and the status, so the judge can be strict; give true science in the brief (the worker invents less); tell it "nothing else, no comments, no blank lines, no code fence".
4. Read every line yourself; change only what is false; say in the commit what the worker drafted and what you changed.

## 2026-12-08, second job: five gym lessons (type `lessons`, 10 files in ONE run)
`gym_lessons.TASK.txt` + `gym_lessons.FACTS.txt` (the only numbers the worker may use, taken from `machine_op solve`) + the lever lesson as the example. RAN: 10 files, 0 stray, all shapes passed, about 10 minutes; `tutorial_video_op check` ok. WHAT THE WORKER GOT WRONG (I fixed it; a `lessons` judge does not exist yet, so only a human caught it): (1) it INVENTED verbs and ops that do not exist (`pulley`, `incline_op`, `wheel_op` ...) in the NOTE row and told the user to "board" and that "every push is a row in the ledger" for machines with no ledger; (2) nothing else false: the physics and the numbers matched FACTS (4x, 4x, 4x, 3x, about 31x, the efficiencies). Lesson for the next brief: say in the TASK which verbs/ops EXIST and forbid naming any other; and build a `lessons` judge that greps every backticked word against the repo (a candidate for `cline_judge_op lessons`). The Japanese is UNREAD by a Japanese speaker.
