---
name: cline-free-worker
description: Use BEFORE writing a bounded, checkable piece of data, docs or a small op yourself, to save tokens - hand the DRAFT to the free `cline` CLI worker (installed, signed in, $0.00) in a scratch folder, then judge it with a script and review it yourself. How to run it safely, the pilot results (good English, weak Japanese, unproven on code), what NOT to delegate, and the checklist before anything it wrote goes into the repo.
---

# The free worker: `cline` (first run and measured 2026-12-06; owner: "use cline when possible to save tokens")

**The idea.** `cline` is a CLI coding agent on this machine with a free model (`cline-free/nemotron-3.5-sup...`, shown as `$0.00`). Your tokens are the expensive ones, so a job that is **small, specified and checkable by a script** goes to it first; you write the spec, a script judges, you review and commit. This follows `17.ai/META-STRATEGY-...` (the harness verdict is the loss; an outside model is a bootstrap tier that must graduate away; promotion is human-reviewed) and the delegation flywheel (spec + locked harness + cheap workers). It never replaces the harness: **its own "verified" is not evidence**.

## 1. Delegate or not (answer in order)
| Question | Yes means |
|---|---|
| Can a script say pass or fail on the result (counts, formats, limits, a case file)? | delegate; if no script can judge it, do it yourself |
| Is the input small and public inside the repo (a lesson, a data file, a doc section)? | delegate; never private data, keys, wallets, `xyzfs/users`, unpublished lore text, or anything the owner called private |
| Is the output DATA or DOCS or a small self-contained op with a test? | delegate; **engine, renderer, shared-C and anything touching the live desk: do it yourself** (reviewing weak code costs more than writing it) |
| Does it need the real window, relay or live desk? | do it yourself; the worker has no way to see the screen |

Good fits (RAN or obvious): narration `LINE` rows, lesson drafts, doc tables, registry rows, boilerplate for a new case file, first-draft translations that you will review.
Bad fits: Japanese you do not review (the pilot mistranslated "Drive Asa" as driving a car), anything with a house rule it must know that is not in the prompt, cross-file refactors, security-relevant code.

## 2. The safe run recipe (every line from a real run)
```
SC=<your scratchpad>; mkdir -p $SC/job && cd $SC/job
cp <only the input files> .          # COPIES, never the live repo: cline starts in "yolo" mode (auto-approves tools)
printf '%s\n' "Task: write ONE new file named X in this folder. Do not edit any other file. ..." > TASK.txt
timeout 300 cline -t 240 --cwd "$SC/job" "$(cat TASK.txt)" 2>&1 | tail -15
```
- State the output format with an example row; state limits (characters, row count); say "do not edit any other file" and "no markdown, no code fences".
- One job at a time (weak machine, `nice` if heavy); never loop it (free quota); a probe call costs a few seconds, a real job about 1-2 minutes.
- Never print `~/.cline/data/settings/providers.json` (OAuth tokens, account ids). If you must inspect config, strip anything with key, token or secret in its name.
- A leftover `cline --cline-hub-daemon` process is the owner's earlier session, not yours; leave it.

## 3. Judge it (all of these, in this order)
1. **Script check first**: row counts equal input counts; step ids match; length limits (awk counts characters in a UTF-8 locale); required characters present (for Japanese, a kana or kanji test); no code fences; **the input files are byte-identical** (`cmp`); nothing else was written.
2. **Read every line yourself.** English was good in the pilot; Japanese had real errors. Fix or reject; never commit a translation you did not read.
3. **Run the real consumer** (the case, the validator, the window) on the result; a file that parses but breaks the consumer is a fail.
4. Only then copy it into the repo and commit **with explicit paths**; say in the commit message that it was drafted by the free worker and reviewed by you, with what you changed.
5. If it failed, say so in your report ("RAN, FAILED: <why>") and do the job yourself; do not retry in a loop.

## 4. What was measured (pilot 2026-12-06, RAN)
Task: narration rows (English + Japanese) for a 7-step lesson, in a scratch folder with one copied file. 1 min 36 s, cost $0.00. Script checks all passed (7 rows for 7 steps, limits, Japanese present, input unchanged). Content: English good; Japanese had a wrong meaning, an awkward line and a dropped detail. The owner's own earlier `cline` sessions on house tasks mostly failed or were cancelled (3 of the last 5), so expect failures on anything open-ended. Update this section when you run another job: one line per job (task, minutes, pass or fail, what you had to fix).

## 5. Where this is documented
`AGENTS.md` (the REQUIRED rule and a route row), `17.ai/META-STRATEGY-...` section 8g, tutorial plan section 17.5, memory `reference-cline-cli-free-worker`.

## 6. Job log (one line per job)
- 2026-12-06, `yt_search.c` (YouTube search op, ~410 lines C): 1 cline run, ~7 min of a ~15 min job, $0.00. Script checks passed after 3 hand fixes (~6 lines: curl body path built before mkstemp, output file unlinked before read, a leak on curl failure) and ONE more by me: the fixture used the wrong JSON shape (`simpleText`), so the oracle passed while 12 of 18 real rows had an empty length (real shape is `runs`). Lesson: a worker-written fixture is not an oracle for real data; always also count against the saved real response.
- 2026-12-06, `lever_op.c` (253 lines C, physics op): 1 cline run, ~4 min, $0.00. Script checks passed after 4 hand-fixed lines, but they were MY brief's mistakes (units mN vs N, tipping direction): state units and a worked example in the prompt. Independent re-check (rebuild, awk) found it correct.
- 2026-12-06, `concept_report_op.c` (437 lines C, cosine report): RAN, FAILED for cline: run 1 timed out after writing only helpers (~260 lines), run 2 was refused by the auto-mode classifier; the subagent hand-wrote ~190 lines (over the 30-line limit). Lesson: a 400-line op with several output sections is too big for one free-worker run; split it into one function per run, or write it yourself. The hand-written part passed an independent awk cosine check.
- 2026-12-06, three router entries (`bank-work/*.behavior.pdl`): 1 run, ~20 s, correct format; 17 redundant SYNONYM rows removed by hand. Measured, not trusted: the 40 pinned router goals unchanged (re-run by me), a held-out goal had NO keyword hit (added `death`, `died`).
- 2026-12-06, hai physics pack (22 sentences + `pack_gen_op`): 2 runs (~3 min), 2 hand-fixed lines; but one sentence CLAIMED an unbuilt game behaviour (dropped items) - read every sentence of text a user will see, and check each against the concept status (PLAN/PARTIAL).
- 2026-12-06, `act_gen_op` (allow-list generator, 296 lines): 1 run, ~4 min, 6 hand-fixed lines by the subagent; my review found it SILENTLY TRUNCATED a 5000-char command to 2047 chars (exit 0, file written). A generator of a safety list must refuse, not cut: always run an over-long input through anything that copies commands, and treat a truncation warning as a finding.
- 2026-12-07, MC parity table (12 Minecraft features vs `verbs.pdl` + `concepts.pdl`, 12 rows): 1 run via the new `cline_job_op` (`_shared-lib/ops/cline_job_op.c` + `_shared-lib/cline_kit/RULES.md`), ~1 min, $0.00; shape checks PASS, every evidence name was a real verb or concept id. Content gaps (input-scope, not invention): `hotbar` and `day and night` NONE (hotbar exists as `hotbar.pdl` but was not an input), health and hunger BUILT as ledger ops although the SHIPPED rmmc rules have both OFF (`hunger_per_turn` 0): a worker reading only concept rows cannot see rule values, so give it `rules` files too. PROBED the same day: this cline build reads NEITHER `.clinerules` nor hook files (`<cwd>/.cline/hooks`, `--hooks-dir`: a logging hook never fired), so the op prepends RULES.md to the prompt and judges the result itself.
- 2026-12-07, owner rule for hand-offs: **never ask the worker for C.** The worker drafts DATA and EVENT PAGES and docs only; every general op an event page needs (a field, spread, threshold, spawn-layer op for clouds, D225) is built first by me, with its harness case, so a page the worker writes only calls ops that exist. SOP per job: (1) name the ops the page will call and check they exist (`ls <app>/ops`, the verbs file); if one is missing, build it first; (2) make a `/tmp/<job>/` folder with only the inputs the task needs (an example entry, the rows, the precedent) and TASK.txt that says which files may be created; (3) run `cline_job_op` with `--maxline`; (4) read every line, check every named op/file against the repo; (5) fix by hand, say in the commit what the worker drafted and what I changed. Trial: D225 clouds entry, 1 run, shape PASS; its recommendation (a CLOUD painter row plus one op) was the wrong shape and I rewrote it.
- 2026-12-07, **can cline write blueprintz pages? (researched by reading, not yet run):** an event page is four small files, `event_pkg/pages/page_N/{condition.pdl, event.ir.pdl, event.pal, cmd_N.sh}` (example `@.apps/rmmc/events/jump/`: condition `COND | trigger | ui`, IR `NODE | id=1 type=rmmc_verb | verb=jump|arg=`). The SOURCE is `condition.pdl` plus `event.ir.pdl` (data, rows `META`/`STATE`/`NODE`); `event.pal` and `cmd_N.sh` are GENERATED from the IR (pipeline: IR > event.pal > cmd_N.sh > mr_<command>.+x; verb pages come from `verbgen`), and the allowed node types are the 52 in `#.ref/menu/event_commands.registry.pdl`. So yes: the worker can draft the IR and condition files as DATA, judged by a script (every `type=` is in the registry, every named verb/op exists, the page compiles with the generator, a harness case replays it). It must NOT write `event.pal` or `cmd_N.sh` (generated, C-like). The blocker for the cloud pages is not the worker but the missing general ops (field, spread, threshold, spawn-layer, D225): `grep` found no field or spawn-layer node in the registry. Long-term aim (owner 2026-12-07): events and harnesses are built so the free worker (and later the in-house models) can do the page-writing, which is how native token spend is weaned off; every op and page therefore ships with a harness case that can fail, because the harness verdict is what the worker is judged on.
- 2026-12-07, **what is feasible for cline in the clouds line, and what is not (see decision log D225 addendum):** NOT the four general ops (SPAWN-LAYER, SPREAD, THRESHOLD, FIELD: C inside `vox_op`, mine, each with a harness case). FEASIBLE for the worker once an op exists: the event pages (`condition.pdl`, `event.ir.pdl`), the RULE rows (altitude, saturation, wind), the `cloud` TILE and BLOCK rows, the concept-bank rows, and the doc drafts; judged by `cline_job_op` plus a harness case. Do not give it the field itself: a field is a projection derived by the fold, never ledger rows per cell.
