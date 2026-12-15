# Teaching `cline` to make things and concept banks: the harness is the teacher (design + first slice, 2026-12-08)

Owner, 2026-12-08: "learn to teach cline how to make things + concept banks using harnesses / FSM or whatever you can; that would be huge leverage." Labels: **BUILT** (RAN, a case passes), **DESIGN** (not built), **IDEA** (not even designed). Decision log: D228.

## 1. The idea in one paragraph

A model is taught by what judges it. The free worker `cline` ($0.00) already writes decent data and docs, but today a human (me) reads the output and fixes it by hand, so the saving is small and nothing is learned. If the **judge is a program that says exactly what is wrong** and the loop is bounded (one repair round), the worker's output improves in the same job, every job leaves a scored row, and the scores tell us which kinds of job can be handed over first. The harness verdict is the loss; the model describes and never sets a number; promotion is human-reviewed (META-STRATEGY, 8g). Nothing here makes the worker trusted: it makes its mistakes cheap, visible and countable.

## 2. What exists (do not rebuild)

| Piece | State |
|---|---|
| `cline_job_op` (`&.widgits/_shared-lib/ops/cline_job_op.c`, 69 lines) | BUILT: runs ONE job in a `/tmp` scratch folder, prepends `cline_kit/RULES.md`, checks inputs byte-identical, no stray file, outputs exist, no code fence, line length. Shape only; never retries |
| Skill `cline-free-worker`, job log | BUILT: 12 jobs with what was fixed by hand; lessons (a worker fixture is not an oracle, it truncates silently, never ask it for C) |
| Tutorial concept weights (Laplace `(prior*2 + 100*pass) / (2 + pass + fail)`, derived by replay from append-only SCORE rows) | BUILT (tutorial plan 17.4): the weight format to reuse |
| `board_probe_op` and its FSM as data (`board_probe.fsm.pdl`): known-good control first, steps as rows | BUILT: the FSM shape to reuse |
| Concept bank `@.apps/rmmc/concepts.pdl` (44 rows) and the concept-bank case | BUILT (data); weights for this bank NOT BUILT |
| `tutorial_video_op check` (lesson and LINE rows agree) | BUILT: already a judge for one job type |

## 3. The model: five parts

1. **JOBTYPE rows (data)** in `&.widgits/_shared-lib/cline_kit/jobtypes.pdl`: `JOBTYPE | id | what | judge | maxline | tier | example`. A job type is one kind of bounded, checkable draft: `kinds` (cloud KIND rows), `concept` (concept-bank rows), `lines` (narration rows), `scenes` (photo rows), later `page` (event page IR). The `example` is a verified row from the repo (few-shot, only harness-verified rows are examples).
2. **A judge per type** (`cline_judge_op <judge> <file>`, BUILT for `kinds` and `concept`): prints one `FAIL | rule | where | what is wrong, in plain words` line per problem and a last `VERDICT|PASS|FAIL`. The failure text is the **teaching signal**: it names the row, the field and the allowed range, so the worker can fix exactly that.
3. **One bounded repair round** (`cline_job_op --judge <type> --repair 1`, BUILT): if the judge fails, the failures are appended to `TASK.txt` ("These problems were found by a script; fix only them; change nothing else") and the worker runs ONCE more. Never more than one repair (free quota, weak machine). The second verdict is final.
4. **A score ledger and a weight per job type**: every judged attempt appends a row to `#.desktop/cline_scores.txt` (`JOB | epoch | type | attempt | pass|fail | seconds`; capped, a runtime file). `cline_judge_op weights <ledger>` derives, by replay, per type: attempts, first-try pass rate, repaired pass rate, and the Laplace weight. The ledger is the only authority; nothing is stored as a number.
5. **A curriculum** (section 4): a type's level opens when the level below has enough passes AND a human says so. The weight ranks what to delegate; it never delegates by itself.

The FSM of one job is data (`cline_kit/job.fsm.pdl`, DESIGN; the first slice has the steps in C): `prepare` (copy inputs to `/tmp`), `brief` (TASK + RULES + example), `work`, `shape` (the existing checks), `judge`, `repair` (at most once), `score`, `copy_out` (a pass is copied OUT of `/tmp` at once; a reboot wipes it, 2026-12-08).

## 4. The curriculum (what the worker learns to make, in order)

| Level | Makes | Judge | Opens when |
|---|---|---|---|
| L0 | one or two data rows (a concept row, a LAYER row) | grammar and vocabulary | now |
| L1 | a table of rows with ranges (cloud KIND rows, RULE rows) | ranges, counts, no duplicates, true sentences read by me | now (the cloud kinds job passed) |
| L2 | text in two languages (LINE rows, lesson text) | `tutorial_video_op check` plus a human reads every line (Japanese is weak) | after L1 weight is 70 or more over 5 jobs |
| L3 | an event page: `condition.pdl` and `event.ir.pdl` (DATA; never `event.pal` or `cmd_N.sh`, those are generated) | every `type=` is in the node registry, every named op exists, the page compiles with the generator, a harness case replays it | after L2, and only once the general ops it calls exist (field, spread, threshold) |
| L4 | a small op with a case | the case | NOT before L3 is solid; the worker has failed here before (400 lines, timeout); split one function per run, or write it myself |

Never delegated: engine, renderer, shaders, shared C, anything touching the live desk or private data.

## 5. Concept banks made by the worker

A concept row is `CONCEPT | id | parent | realized by | status`. The `concept` judge (BUILT) checks: five fields, a valid status (BUILT, PARTIAL, PLAN), an unused id, a parent that exists in the bank or in the same file or is `-`, and, for BUILT or PARTIAL, that the named realizer exists in the repo (a verb, op or case). A PLAN row may say `none yet`. A model may DESCRIBE a concept in one fixed line; it never writes a weight. The prior weight of a concept stays a human-promoted number, and the evidence for it is harness SCORE rows (tutorial plan 17.4), so the bank learns from what the harness measured, not from what the model claimed. DESIGN: a `weight` column for the rmmc bank derived the same way.

## 6. Subagent (Claude) and cline: who does what

One at a time, always, and never next to a build (weak machine; see CPU pitfalls 35: a wait loop froze it). `cline` drafts data and docs at L0 to L3. A Claude subagent is for C or code that needs a judge it can run. Both are judged by the same judges and both leave rows in the same ledger, so their costs and pass rates can be compared. Waiting for either: `run_in_background` and its completion notice, never a spinning loop.

## 7. IDEA: clouds as places (museums), exhibits drafted by the worker

Owner 2026-12-08: clouds could be entities and also places, such as a floating museum with a rocket and a plane in it. In the house shape: a cloud entity row (kind, cell, altitude) gets an optional `place` (a desk id); the interior is an ordinary desk (rooms, doors and interior already exist for buildings), and each exhibit is a `MODEL` row set (the vehicle models, rocket and plane) placed by event rows. The worker's part is DATA only: an exhibit plate (name, a one-line true description, the model id it shows), judged by a `exhibit` judge (the model id exists, the description is one sentence, no invented facts). NOT BUILT; first test when the cloud entity op exists. Open question for the owner: is the museum entered from the ground (a door in the cloud's shadow) or by flying (the plane)?

## 8. Design-choice answers (DESIGN-CHOICE-TEST)

1. One authority per fact: the ledger of scores owns pass rates; jobtypes.pdl owns what a job type is; the repo owns examples. 2. Modular: a new job type = one row and one judge function, no change to the runner. 3. Scalable: the tenth job type costs one row and one judge; judges can be existing ops (`tutorial_video_op check`). 4. Long term: this is the attrition path: the same judges later score an in-house model, and the ledger is verified training data (only harness-generated rows). 5. House shapes: data rows, one op each, a harness case that can fail, a capped runtime file. Recommendation: build it as `cline_judge_op` plus options on `cline_job_op` (not a second runner). Risks: the free quota (so one repair only), a judge that is too weak (a fixture is not an oracle: judges count against saved real data), a worker that "fixes" by deleting rows (the judge checks the row count equals the brief's).

## 9. First slice (built 2026-12-08) and tests

BUILT: `cline_judge_op` (judges `kinds` and `concept`, verb `weights`), `cline_job_op --judge --repair`, `cline_kit/jobtypes.pdl`, harness case `cline_teach` (a stand-in worker so no network and no quota is used): a good file passes; each bad file fails with the right rule NAMED (range, field count, duplicate id, missing parent); a worker that fixes its output after the failure text passes with `repaired=1`; a worker that never fixes it stops after exactly 2 runs (it cannot loop); the ledger gets one row per attempt; the weight of a known ledger is the hand-computed number. NOT BUILT: the FSM as data, the `page` judge (L3), `lines` and `scenes` judges, the exhibit judge, a weight column in the concept bank, an automatic example picker.

KPIs (TARGET): first-try pass rate and repaired pass rate per job type read from the ledger; 80 percent repaired pass on L1 over 5 jobs before L2 opens; zero worker edits of inputs; zero retries beyond one.
