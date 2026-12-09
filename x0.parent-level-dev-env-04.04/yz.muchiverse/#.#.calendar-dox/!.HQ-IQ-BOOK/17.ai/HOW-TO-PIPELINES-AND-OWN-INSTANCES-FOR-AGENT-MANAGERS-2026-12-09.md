# How to run, resume and prove a pipeline, and how to work on an OWN COPY of an app (for agent managers; 2026-12-09)

Audience: an agent or person who manages other agents working on this house and wants jobs that can be handed over, resumed the next day, and checked without trusting anyone's report. Design and gaps: `INDEXED-HARNESS-FSM-PIPELINES-DESIGN-AND-GAPS-2026-12-09.md` (D241). Every command below was run on 2026-12-09 against the installed binaries; the output shown is the real output. Labels: RAN (run today), NOT BUILT (do not rely on it).

House = `44.xyz.01.00`. Quote paths (`&`, `@`, `#`).

## 1. The two ideas in one minute
- A **pipeline** is a data file of numbered **stages**. Each stage has an `op=` (the command), what it `makes=`, the `check=`s that prove it, and `look=1` when its product is a picture. **State is never typed in:** `pipe_op` derives it from an append-only, hash-chained **ledger** of rows (RUN, EXIT, CHECK, LOOK).
- An **own instance** is a throwaway COPY of an app in `/tmp/inst_<name>` with its processes recorded by exact pid, so a stage can play or photograph a game without touching the owner's windows or data. `instance_op` makes it and removes it.

Why this matters to a manager: a stage is **proven** only when it exited 0, every check has a PASS row, a picture has a LOOK row (a person or the lead agent opened it and wrote what is on it, bound to the file's hash), and nothing upstream was re-run after it. A chat message cannot make a stage green.

## 2. Where things are
| Thing | Path |
|---|---|
| the op | `&.widgits/_shared-lib/ops/+x/pipe_op.+x` (source `ops/pipe_op.c`, header = full usage) |
| own-instance op | `&.widgits/_shared-lib/ops/+x/instance_op.+x` (source `ops/instance_op.c`) |
| a REAL pipeline | `@.apps/doom/pipes/skin.pipe.pdl` (build the skin generator, paint the imp and the demon, check 1633 rows and the eye pixel) |
| fixtures to copy from | `&.widgits/_shared-lib/harness/fixtures/pipe_run.pipe.pdl`, `pipe_resume.pipe.pdl` (a picture stage), `instance_demo.pdl` |
| cases that prove the ops | `pipe_state` (25), `pipe_run` (28), `instance_lifecycle` (22) in `&.widgits/_shared-lib/harness/cases/` |

## 3. Run a pipeline (RAN)
Set three variables, then use `resume`. `HOUSE` and `PIPE_DIR` are read by `${HOUSE}` and `${PIPE_DIR}` inside the pipeline file; `PIPE_ACTOR` is written into every RUN row so the ledger says who did it (`agent:<name>` or `human:<user>`).

```
cd <house>
export HOUSE="$(pwd)" PIPE_DIR=/tmp/my_run PIPE_ACTOR=agent:<your-name>; mkdir -p $PIPE_DIR
PO='&.widgits/_shared-lib/ops/+x/pipe_op.+x'; P='@.apps/doom/pipes/skin.pipe.pdl'; L=$PIPE_DIR/pipe_ledger.txt
$PO "$P" $L show          # 1 build_skin_op never / 2 paint_imp blocked / 3 paint_demon blocked
$PO "$P" $L why 2         # blocked: needs stage 1 (build_skin_op) which is never
$PO "$P" $L run 2         # refused, exit 5: stage 2 needs stage 1 ... which is never
$PO "$P" $L resume        # runs 1, 2, 3 and their checks; prints: all stages proven
$PO "$P" $L show          # all three proven
$PO "$P" $L verify        # ok rows=9   (3 RUN + 3 EXIT + 3 CHECK)
```
The ledger is a runtime file (never commit it). Hand the job to another agent by giving them the pipeline path and the ledger path: they run `show`, then `resume`, and continue from the first stage that is not proven.

### The commands
| Command | What it does | Exit codes |
|---|---|---|
| `show` | one line per stage: `<n> <name> <state>` | 0 |
| `why <n>` | every reason the stage is not proven (`ok` when it is) | 2 unknown stage |
| `run <n>` | run one stage and its checks | 5 a needed stage is not proven; 6 `gate=cpu` and `PIPE_CPU_GATE` not set; 1 the stage is not proven afterwards; 8 ledger locked by another writer |
| `check <n>` | run only the checks of a stage that exited 0 | 5 no successful EXIT yet |
| `resume` | run forward to the first stage that is not proven | 7 stopped at a picture that needs a LOOK row |
| `verify` | `ok rows=N` when the hash chain is whole | 40 a row was edited or removed |
| `add look <n> <png> <who> <what you see ...>` | record that you opened the picture | 3 the file is missing |
States: `proven`, `never`, `blocked` (a needed stage is not proven), `running` (a RUN with no EXIT), `failed`, `checks-pending`, `look-pending`, `look-stale` (the picture changed after it was looked at), `stale` (an upstream stage was re-run after this one ran).

## 4. A picture stage (RAN)
`run` and `resume` never look at pictures. A `look=1` stage stops `resume` with exit 7 until a person or the lead agent writes the LOOK row:
```
R=&.widgits/_shared-lib/harness/fixtures/pipe_resume.pipe.pdl
$PO "$R" $PIPE_DIR/rled.txt resume
#  stage 2 (picture) is never: now look-pending
#  waiting: stage 2 (picture) needs a LOOK row from a person or the lead agent (pipe_op add look 2 <png> <who> <what you see>)   exit 7
$PO "$R" $PIPE_DIR/rled.txt why 2        # look-pending / no LOOK row: nobody has opened the picture and said what is on it
$PO "$R" $PIPE_DIR/rled.txt add look 2 $PIPE_DIR/pic.png human:you the plate covers most of the belly patch
$PO "$R" $PIPE_DIR/rled.txt resume       # runs stage 3; all stages proven
```
Rules for the LOOK row (decided by precedent, design doc section 13): OPEN the PNG yourself first, then describe what is on it. A subagent's description is a draft; the lead agent or a person writes the row. If the picture file changes afterwards the stage reads `look-stale`.

## 5. Write your own pipeline
One `.pipe.pdl` per pipeline (pipe-separated rows, `#` comments). Copy `skin.pipe.pdl` and edit:
```
PIPE   | my_job | Title
STAGE  | 1 | build  | op=gcc;-O2;-o;${PIPE_DIR}/x.+x;${HOUSE}/path/x.c | makes=${PIPE_DIR}/x.+x
STAGE  | 2 | run_it | needs=1 | op=sh;-c;${PIPE_DIR}/x.+x > ${PIPE_DIR}/out.txt | makes=${PIPE_DIR}/out.txt | check=has_text
STAGE  | 3 | photo  | needs=2 | op=<command that writes a png> | makes=${PIPE_DIR}/p.png | look=1
CHECKDEF | has_text | grep;-q;ok;${PIPE_DIR}/out.txt | exit0
```
- `op=` and `CHECKDEF` commands are **argument lists separated by `;`**, started directly with `execvp`: no shell, so a `;` inside an `sh -c` script splits it. Write `a && exec b`, never `a; b`.
- `${NAME}` comes from the environment; an unset name REFUSES (exit recorded as 2) instead of running with an empty argument.
- **A harness case as a check (RAN):** run the case in a stage, then read its verdict file in a `CHECKDEF`: `STAGE | 1 | run_case | op=sh;-c;cd ${HOUSE}/&.widgits/_shared-lib/harness && rm -f results/<case>.txt && HOUSE=${HOUSE} nice /tmp/prisc <case>.pal | check=case_ok` and `CHECKDEF | case_ok | grep;-q;VERDICT|PASS;${HOUSE}/&.widgits/_shared-lib/harness/results/<case>.txt | exit0`. The runner exits 0 even when a case fails, so the VERDICT line is the proof, not the stage's exit code. A `|` with no spaces around it is fine inside an argument; ` | ` with spaces splits the row.
- A stage that exits 0 but did not make its `makes=` file is recorded as **exit 3** (a stage cannot claim work it did not do). A stage that outlives `PIPE_LIMIT` seconds (default 600) is killed and recorded as **exit 99**.
- `gate=cpu` wraps the op in `cpu_gate`: set `PIPE_CPU_GATE="<path to cpu_gate.+x>;<house>"` first, otherwise the stage is refused (6). Heavy stages (compiles, engines, TTS) need this.

## 6. Work on an own copy (RAN with a fake house and once with the real rmmc board on debil)
```
instance_op <recipe.pdl> plan  <house>     # what would be copied, what is always excluded, the processes
instance_op <recipe.pdl> start <house>     # copy, then start the PROC rows
instance_op <recipe.pdl> status            # <id> pid=<n> alive|dead|reused
instance_op <recipe.pdl> stop              # kill each recorded process group by EXACT pid, delete the copy
```
Recipe rows: `INSTANCE | name | dest=/tmp/inst_<name>`, `INCLUDE | <path relative to the house>`, `EXCLUDE | <extra tar pattern>`, `ENV | NAME | value`, `PROC | id | argv;argv | wait=<file>`. See `fixtures/instance_demo.pdl`.
What the op refuses or never does, in code: a dest outside `/tmp/inst_` (or with `..`, or inside the house) is exit 2 before anything is touched; `xyzfs/users`, `.git`, `#.NNEST_ASSETS`, `node_modules` and `results` are NEVER copied; a second `start` is exit 5; a second `stop` is exit 6; a pid whose start time no longer matches the record is NOT signalled ("reused"); nothing runs through a shell.
**Found by the first real run (debil, 2026-12-09):** `stop` also sweeps escaped processes (cwd or an argument under dest), `wait=<file>@<seconds>` and `once=1` exist, and a draft recipe for the rmmc board is `@.apps/rmmc/instance.rmmc.pdl` (it ran once; it still sequences with sleeps and was not re-run after the sweep).
**Never** point an agent at the owner's live window or the live checkout state: an own instance is the only place an agent drives a window (memory: never drive the shared rmmc window).

## 7. A manager's checklist (from today's mistakes)
1. Ask for the ledger, not the report: `show`, then `verify`. A report is a claim.
2. A picture is not proven until a LOOK row exists; ask who opened it.
3. After ANY engine, op or data change, `show` again: upstream re-runs make downstream stages `stale` on their own.
4. One heavy stage at a time (`gate=cpu`); never start a stage that needs a window without an own instance.
5. Case files split their arguments on ` | `: no pipe character or `||` inside a shell string in a harness case (hit four times on 2026-12-09); use `a && b`, `if ...; then ...; fi`, `awk -F[|]`.
6. Counts pinned in cases (tutorials, steps) break when data is added; update the pin and write the hand arithmetic in the check name.
7. Kill only exact pids you started; never `pkill -f`; the ops above do this for you.
8. Commit only your paths (`commit_scoped`), say what a free worker drafted and what you changed; log a failed worker run in the skill.

## 8. What is NOT built (do not rely on it)
No `pipes` window yet (a read-only view of the ledger, design section 7). No `find` verb to route a goal in words to a pipeline. No real recipe for an app (rmmc or Doom) in `instance_op` and no ssh-to-debil mode (see the design doc, gap G1). Stage children are not registered with `proc_reg_op`. A stage keeps only the first line of its output. Two pipelines cannot share an artifact (`needs=` is within one pipeline).

## 9. Proof the tools do what this page says
`pipe_state` 25 checks, `pipe_run` 28, `instance_lifecycle` 22 (all PASS 2026-12-09, each with a sabotaged build or a control that fails when a rule is removed). Commits: `1839c5d73`, `b8dbcc9d6`, `66a2efaec`. Run any of them: `cd &.widgits/_shared-lib/harness; rm -f results/<case>.txt; HOUSE=<house> /tmp/prisc <case>.pal; tail -1 results/<case>.txt`.
