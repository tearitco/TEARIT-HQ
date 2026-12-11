# Free-worker cut-offs and what they left behind (2026-12-11)

**Who wrote this:** Haiku 5.5 (Claude Code session), for the owner.
**Why:** the owner asked where the hai worker was cut off and for a summary of its work. Two free-worker runs today ended at their time limit without their notes. This doc records what each one did, what I fixed by hand, and what is still open.

Labels: **OBS** = seen in a log or file today. **DONE BY ME** = a hand change I made after the worker stopped. **OPEN** = not done.

---

## 1. The hai worker: school op (`ops/hai_school.c`)

### What it was asked to do (OBS)
- Job folder: `/tmp/claude-1000/s/859991998411/scratchpad/school-job/` (scratch copy; the live repo was not touched by the worker).
- Task: write one C file, `ops/hai_school.c`, the op of the hai school pilot. It runs lessons, unit quizzes, a course test, a final exam and a gate, from append-only ledger rows. The spec and judge are `#.hai/harnecient-hai/cases/hai_school.pdl` (22 checks).
- Model: `opencode/seaglass-alpha-free`. An earlier run on `opencode/hy4-flash-free` never wrote a file (stalled, 10 minutes, no output).
- Time limit: 600 s (`timeout 600`), started 01:51:48.

### Where it was cut off (OBS)
- The log (`oc-out-seaglass.txt`) stops at 02:01, in the middle of its own checks. Its last command was `grep -n 'cmp256\|cmp64' ops/hai_school.c`, that is, it was checking its own comparator names.
- The process was gone by 02:02:43 (the process check showed nothing alive).
- **Not written:** `NOTES.md` (no self-report, so no record of its test runs) and the word `DONE`.
- **Not reached:** its build check. The op had never compiled.

### What the op looked like when it stopped (OBS)
- 352 lines, one file, no header of its own.
- Two `qsort` calls named comparators that were never defined, `cmp256` (line 217) and `cmp64` (line 229). That is a compile error.
- It defined `cmpstr` (line 206) and never used it. That is a warning.
- The rest of the file read correctly on my line-by-line review (row parsing, latest-row logic, duplicate lessons skipped, scoring with the pass marks, the gate, the printed lines, no system or popen calls).

### What I changed by hand (DONE BY ME)
- Two lines: both `qsort` calls now use `cmpstr`. Nothing else changed.
- The original is kept beside it as `ops/hai_school.c.worker-original` in the scratch folder, so the change can be seen by diff.
- The `cmpstr` comparison is the same function the worker had already written, so this is the smallest possible fix. It is still a fix made by me, not by the worker.

### Results after the fix (OBS)
- Build with the house flags (`gcc -std=gnu11 -Wall -Wextra -O2`): zero warnings from the op.
- The hai school case (`hai_school.pdl`): **22 PASS, 0 FAIL** in two runs (`case1.out` at 02:03, `case2.out` at 02:04, both in the scratch folder).
- The hand values the case checks: unit 1 quiz 100%, unit 2 quiz 66% (fails the 70 mark), course test 3/4 = 75% (passes on the boundary), final 2/4 = 50% (fails), gate closed, a shuffled key gives 0%, and the answer key never reaches the ledger.

### The sabotage that found a real defect (OBS)
- I made a copy where the course-test pass mark is 76 instead of 75 (`mut1`). Three checks caught it: the final exam is refused, the final's exit code is wrong, and the report line for the final is wrong.
- The boundary check (`TEST ... 3/4 75% PASS`) **still passed** under the mutant, so the case missed one part of the sabotage.
- Reason (OBS, read in the op): the gate uses one copy of the rule (`test_ok`, `final_ok`), and the printed `TEST` and `FINAL` lines use another copy written into `print_test` and `print_final`. Two copies of one rule can disagree, and here they can.
- A second mutant folder (`mut2`, `case_mut2.pdl`) exists with `run.out`, dated 02:04. I have **no recorded result** for it in this session. It must be re-run before anyone quotes it.

### Still open (OPEN)
1. **One copy of the pass-mark rule.** The printed lines and the gate must read the same function. Fix in the op, then rerun the sabotage (76) and confirm the boundary check fails.
2. **Commit.** The op, the case and the fixtures are not committed in the hai repo. Only the op and the case should go in, with explicit paths.
3. **Notes.** There is no `NOTES.md`. The op's own run output has to be recorded before the op is called tested.
4. **Length.** The op is 352 lines. The brief said under about 350. Close enough to keep, but say so in the commit.
5. **Book 28 changed on disk** (`#.hai/harnecient-hai/book/28-vocabulary-grade-tests-design-2026-12-10.md`) while I was working. I have not reviewed that change.

---

## 2. The +fx worker: the phone app's op (`projects/fx/ops/fx_phone_op.c`)

### Where it was cut off (OBS)
- Model `opencode/seaglass-alpha-free`, launched 02:47:52 with `timeout 900`. The timeout would have ended it at about 03:02:52.
- The log stops at 03:02 with the output of its own test run (`n_t=3`, `n_i=5`, `n_a=3`), still checking.
- Exited by 03:03:17. **No `NOTES.md`, no `DONE`.**

### What it produced (OBS, and what I checked)
- It wrote the op in one go, 722 lines. It compiled with zero warnings and zero errors on my build.
- I ran the hand values (eight checks): the OPEN row, six pair buttons, fact indices 0 then 1, two trades, the refusal with no row, balances equal to the replay, the account page newest-first, and the module loop ending when its parent exits. **All matched.**
- I read every line. No forbidden calls (`system`, `popen`, `exec`, `fork`).

### What I changed afterwards (DONE BY ME)
- The owner changed the money rules (100.00 start, 100.00 a month, changeable at the start). I edited the op myself, for speed, and it is now 844 lines. That is a deviation from the house rule for bounded drafts, and the commit message `ac997ac22` says so.
- The new checks (ten, on a scratch instance with a fixed clock) all matched.
- The op is committed in `ac997ac22` with its design doc.

### Still open (OPEN)
- The worker's `NOTES.md` was never written, so the worker's own run record does not exist. My checks are the record.
- **Tab colour: fixed in git by another Claude session, commit `73026c7c5`** (author tearitco, 03:13). The fx tab bar was sharing the phone chrome's css class, so both looked blue. The fix gives fx its own green classes (`tab-bar fx-tabs`, `tab fx-tab`) and repeats the phone's blue chrome rules in `fx.css`. I did not make that change and have not reviewed it. **Not yet seen on screen:** the phone reads its css only at start, so phone 2 needs a relaunch (asked, not done). The pixel counts before and after the reinstall were the same, which the commit itself calls inconclusive.

---

## 3. What went wrong in the process, and the fix going forward
1. **Limits cut the notes.** Both workers hit their time limit before they wrote their notes. The task file asked for `NOTES.md` at the end, which is the last thing a worker does.
   - **Fix:** ask the worker to write `NOTES.md` after each step (a running log), not only at the end.
2. **A worker's "compiles clean" is not a test run.** The school worker never compiled its own file, and its last grep was looking for the names it had failed to define.
   - **Fix:** add a compile step to the task's checklist, and have the judge build first and report the build result before any case runs.
3. **Hand fixes were easy to lose.** The school op's fix lived only in the scratch folder.
   - **Fix:** record every hand change in this doc, or in the commit, with a diff.
4. **Two copies of one rule.** The school op's pass marks are in two places. A worker writes the second copy without noticing the first.
   - **Fix:** one function per rule; the case must sabotage each copy separately.

## 4. External references
- Skill and pack: `.claude/skills/cline-free-worker/` (`SKILL.md`, `TASK-TEMPLATE.md`, `pack/`).
- hai school spec and judge: `#.hai/harnecient-hai/cases/hai_school.pdl`; op `#.hai/harnecient-hai/ops/hai_school.c` (uncommitted).
- hai book 28 (school design): `#.hai/harnecient-hai/book/28-vocabulary-grade-tests-design-2026-12-10.md`.
- +fx project: `44.xyz.01.00/&.hq-apps/app-edit/projects/fx/`; commits `85b0a17b2` (v1), `ac997ac22` (money rules) and `73026c7c5` (tab colour, another session).
- +fx design doc: `16.game/PLUS-PHONE-FX-APP-DESIGN-2026-12-11.md`.
