# Smaller modules for free workers, and training the in-house model (hai-cli / tomom) from every job (PLAN, 2026-12-22)

Owner 2026-12-22: "get better at prompting for smaller modules from free models, and always be training hai-cli in house tomom attrition model so we can be getting jobs done in house thru fsm/harnesses." Labels: OBS = measured this week, DESIGN = not built. Companion: `META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md` (the vocabulary and rules; read it first). Note: I did not find a specific new Grok message in `13.agent-coms/GROK/`; if one exists, point me at it.

## 1. What the art swarm measured (OBS, civ sprites, 2026-12-20..22)
- One 3-sprite brief per job: 12 jobs, 3 accepted. One sprite per job with a 300 s limit: run 2 = 23 of 40 accepted.
- Run 6 (30 one-sprite jobs): debil opencode 10/10, mac opencode 6/10, jb kilo 3/10. Run 7 (same day, later): 2 of the first 14 accepted, debil 1 of 8. So the acceptance rate depends on free-model load, not only on the prompt; plan for 20-90 % and retry.
- The judge (rows x width, palette letters, opaque share, a required colour) catches stubs. It does NOT judge looks: I read samples (some blobby, e.g. robot_soldier).
- A run only fails cheaply if each job is small. A 900 s timeout cost ~75 min per failed job.

## 2. Prompting rules for small modules (do these every time)
1. **One output, one file, one judge.** A job produces exactly one artifact the script can accept or refuse (one sprite, one RULE row set, one 20-line doc section). Never "also".
2. **Fixed shape in the prompt.** Show one accepted example and the exact format (rows x columns, allowed letters). Models copy shapes far better than they follow prose.
3. **Give the vocabulary, not the goal.** Name the palette letters and what each is for, not "make it look good".
4. **Small input pack.** Only the files the task needs, copied to scratch.
5. **Time box:** 300 s per job, 5 models in order, three jobs at a time; a failure is re-drawn from the folder state (the missing list is recomputed).
6. **Judge first, read second.** The judge must fail on a stub (negative-test it). Then a person reads, because acceptance is not quality.
7. **Split by checkability.** If I cannot write the judge in 20 lines, the module is still too big; split it until I can.
8. **Weak spots seen:** Japanese text (needs a native check), sprite silhouettes (blobby), invented numbers (mark GUESS).

## 3. Every job becomes a training row (DESIGN; cheap, do first)
`oc_job_op` and `art_swarm_op` already know: task name, machine, model tried, accepted or failed, seconds. Today that lives in `.out` files that get overwritten. Write one append-only row per attempt to a ledger (`tool_log` is the existing home; check `tool_log` / `tool_score` before inventing a file):
`JOBROW | date | task_kind | module | machine | model | seconds | verdict(ACCEPTED/FAILED/BUSY) | judge_name | tokens_if_known`
- The harness verdict is the loss (META-STRATEGY section 3). Only ledger rows count as training data; a worker's own claim does not.
- BUSY rows are tagged separately so job-runner contention is never counted as model quality (run 4 read 0/60 for that reason).
- Cap the file (runtime-file rule) and add it to the growth standard.

**Real requests (2026-12-28): `req_log_op`, not `tool_log`.** `tool_log` takes harness-made rows only; the words JB really says go to a separate log on the laptop (`~/.local/share/house-listener/requests/`, 600 in a 700 folder, 2000 rows, OFF until `req_log_op on`, `forget` deletes it; never in the repo, never sent to a worker or outside model). Verbs: `on off add out count forget`; it refuses over-long text, e-mail, long digit runs, secret words and home paths (the filter can miss: JB reads rows before any are trained on). `luna.sh` logs only words Luna acted on, with the hand router's pick as a shadow. Proof: harness case `req_log`.

## 4. The in-house path, in order of cheapness (DESIGN)
**Rung 0, now: route by measured score.** From the JOBROW ledger compute accept rate per (task_kind, machine, model) and make `art_swarm_op` pick the machine list from it instead of by hand (the "derive route weights from tool_log" answer already in the meta-strategy doc, section "Answer to the hai agent").
**Rung 1: template composers, no model.** For sprites: an op that builds a 32x20-29 sprite from a small parts table (body, roof, hull, wheels, flag) and the palette letters, keyed by a short spec line (`kind=ship hull=long sails=2 colour=R`). A harness case checks it against the same judge. The model's job shrinks to writing the ONE spec line (fixed grammar), which is the tomom "DESCRIBE a fixed line, never set a number" rule. Many units/buildings (trireme, galleon, frigate, cannon, tank) are the same few templates with different parameters.
**Rung 2: FSM + harness for the loop.** hai-cli drives: pick missing name -> ask the in-house tomom for a spec line -> compose -> judge -> install or retry with the next parameter set. All verbs are ops (D92); the state of the run is rows, not memory.
**Rung 3: train tomom on accepted rows only.** Training pairs = (name, hint, accepted sprite or accepted spec). Promotion of any weight is human-reviewed, never automatic. Validation = the same judge plus a held-out set of names; a rung is real only when it beats the free swarm on accept rate for the same names.
**Rung 4: drop the outside model per task kind** when the in-house route holds >= the swarm's accept rate on held-out names for two weeks of rows.

## 5. Concrete next steps (each is one small job)
1. Add the JOBROW append to `oc_job_op` / `art_swarm_op` (C, with a harness case that a failed job writes a FAILED row and a BUSY job writes BUSY). Owner of the file: me.
2. Op `art_route_op` printing the best machine list from the ledger.
3. Spec grammar for the sprite composer, parts table, and judge reuse (`jobs/cite_judge.awk`, `judge.sh`). Free workers draft the parts table; I read every line.
4. First composer harness case: 5 spec lines -> 5 sprites that pass the existing judge, plus a negative (bad spec refused).
5. Report the accept rate of free swarm vs composer on the same 20 names.

## 6. What is NOT claimed
No composer, route op or JOBROW ledger exists yet. The accept rates above are from a handful of runs on days with different free-model load. Nothing here has been shown to beat the free swarm.
