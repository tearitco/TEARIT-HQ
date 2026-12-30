---
name: reusable-tools-and-swarm
description: Use BEFORE building any one-off (a page, a model, a planet, a doc pipeline, a hand-run chain of ops) and before starting free-worker jobs. The owner's rule (2026-12-19) - never just build and leave; every build leaves a reusable tool or generator, a harness case, and a how-to so the next agent spends no tokens re-discovering it - and swarm the free workers on ALL machines (debil, mac, jb) in parallel with oc_job_new_op.
---

# Build the tool, not the one-off (owner, 2026-12-19)

Owner: "don't just build and leave: no reusable tools and harnesses. Save tokens for future agents too." And: "swarm using all machines whenever possible."

## The rule
A change is not done until it leaves behind, in git:
1. a **reusable op or generator** (a small C op with a header comment: usage, input rows, limits, exit codes), not a hand-run chain of commands in a chat;
2. a **harness case** (pal + `.pdl`, see `&.widgits/_shared-lib/harness/README.md`) that can fail (a negative control) and has a vacuity guard;
3. a **how-to** in the ONE doc the AGENTS.md route table points to (do not scatter new files); say the exact command line.
If you did the work by hand first to learn it, say so, then turn the working chain into the op before you commit. Search the house for the tool first (`geom_op`, `geom_xform_op`, `rmmc_biome_op`, `pdl_model_split_op`, `instance_op`, `oc_job_new_op` all existed or were built this way); reuse beats a rewrite.

## The world-building chain (what exists, 2026-12-19; observed)
model library (`planet_model_library.pdl`, Death Star plans in XO `#.GROKIN/death-stars/`) -> `pdl_model_split_op` (per `# FILE:` section, lowest z moved to 0) -> `geom_xform_op` (move, scale, quarter-turn) -> `geom_op <geometry> <biomes> <geom3d> [tiles]` -> `rmmc_biome_op <biomes+tiles> <page_dir>` (repaints a flat page; refuses boards over 256 cells and heights over 35 levels) -> page folder (cells, map, geom3d, ...). A one-call wrapper `page_from_model_op` is being drafted (job `pagemodel`). Tools live in `@.apps/0_the_title_screen/ops/`.

## The swarm (free workers on every machine, in parallel)
- Make a recipe: `&.widgits/_shared-lib/ops/+x/oc_job_new_op.+x <name> <debil|mac|jb> <task.txt> <out> "<judge>" <input files...> > x.job.pdl` (jb added 2026-12-19). Inputs are COPIES in a scratch folder, basenames unique, no `..` or single quotes in paths or the judge.
- Run: `oc_job_op.+x x.job.pdl run <house>`; it tries 5 models in order and keeps the first whose output passes the judge. Run different jobs on different machines at the same time (one background command, `&` and `wait`); one job per machine.
- Machines: debil `debil@10.0.0.16` (also boots Windows at another address; ssh refused = changed host key, never override, ask the owner), mac `lfs.master@10.0.0.144`, jb `jb@10.0.0.187`.
- A timeout of 10 to 20 minutes is normal (free quota). WAIT for it, do not go on without the worker's result (owner rule). Poll nothing; use `run_in_background` or a Monitor.
- The JUDGE is a script, shown FAILING first on an empty or wrong output. Hand-value judges (C) or `jobs/cite_judge.awk` for evidence reports. A judge that rejects every model may be your bug: run its steps by hand on the saved scratch output before blaming the workers (2026-12-19: my judge demanded exactly 2 files; the input had 3).
- Read every line of what the judge accepted. Say in the commit what the worker drafted and what you hand-fixed. Free workers draft bounded data, docs and small ops; engine, shader and renderer code stays yours.

## Never
- Never `-f` add a gitignored binary (`ops/+x/` is ignored); commit the source.
- Never print keys, never override ssh host-key checks, never touch `xyzfs/users`.

## UPDATE 2026-12-20: art swarm tools, local kilo, timeout (read before any bulk free-worker job)
- **Catalog + swarm (civ art, reusable pattern):** `@.apps/civ-planet/art_catalog.pdl` (data: every sprite the game could need) -> `art_swarm_op <house> <catalog> <brixels_dir> <kit_dir> <workdir> <per_job> <width> <machines> plan|run [max]` writes one brief per few names, builds the jobs, runs waves, installs accepted sheets with `art_install_op` (validated, all-or-none, blue + red). A failed job is simply redrawn on the next run. A person still READS every picture. Cases `art_swarm`, `art_install`.
- **Runner limit:** `oc_job_op` allows THREE jobs at once ACROSS ALL AGENTS (a fourth gets `BUSY`). Never launch nine at once: use waves of <= 3, and check `ps` for other agents' jobs.
- **Timeout:** the generator wrote 900 s per model, so one failed job cost ~75 min (5 models). Use `ART_TIMEOUT=300` (art_swarm_op sets it in the job row); owner: 5 min is enough. Use ONE sprite per brief when the models are overloaded.
- **Machines:** `oc_job_new_op <name> debil|mac|jb|local ...`. `local` = this machine with the `kilo` CLI (kilo free models, no ssh), verified live. `kilo` is also installed on debil (`/usr/local/bin/kilo`) and jb (`~/.kilo/bin/kilo`, NOT on the default ssh PATH: a plain `which kilo` there says "not found"); a remote kilo worker template is not built yet. Check a tool with the full PATH before saying a machine lacks it.
- **Hygiene:** never write a stray `python3 -` (it waits on stdin and hangs the shell); stop only your own pids.

## UPDATE 2026-12-21: when a choice is open, build the HYBRID with an on-screen variable (owner rule)
Owner: "instead of asking or omitting always choose a hybrid path that allows the user to change using an onscreen / in-menu variable GUI." Origin: Mothra base on the Earth planet; I asked which scale and which meaning, and the owner answered "do both. hybrid... add a button to scale it manually through the relay... not guessing."
**The rule:** when two designs, a size, a scale, a position, a colour or a mode could each be right and I cannot measure which, do NOT (a) stop to ask, (b) pick one and leave the other out, or (c) hard-code a guess. Build BOTH paths, make the choice a VARIABLE that is data (a row in a `.pdl` or the ledger), and give it an on-screen control the owner can change live: a button or menu cell that runs ONE op (change the variable, regenerate what depends on it, append the reload marker) and that the relay can press like a person. Ship a sensible default, say it is a default, and label it ASSUMED.
**How (the paradigms already in the house, reuse them):** (1) the variable lives in a ledger or `.pdl` row, changed only by a verb (no ghost data; e.g. `place_piece_op scale`); (2) a projection op regenerates the dependent file from it (`piece_project_op`); (3) the running engine reloads when a marker file grows (`geom3d.marker`; sizes, not mtimes); (4) the control is a game-bar or menu cell fed from data (`gmbar_N_label` / `gmbar_N_act` in the driver feed, rows from a `buttons.pdl`), one op per button, no shell metacharacters; (5) a harness case judges the op with hand values and a mutant, and the proof is a photo of two settings.
**When it is still right to ask:** only when the choices are irreversible, cost money or outward reach, or touch the owner's live data. A scale, a view, a size or a look is never one of those.
**Tests:** before presenting a result, say which variables are tweakable on screen and how to press them (the owner then drives them, and the relay can too).

## RULE 2026-12-23 (owner): do NOT use a free worker when it costs more than doing it myself
"dont use free work if it costs more." Free is only free when the TOTAL cost is lower: brief + wait + READ every line + fix + re-run. Decide before offloading:
- Offload when the output is bounded and a script can judge it (sprites, data tables, doc drafts, a new op beside a harness case) and I would spend more reading than the brief costs.
- Write it myself when the change is small and sits inside dense existing code I must read anyway (example 2026-12-23: the buildings slice in the 951-line `civ_op.c` was ~10 sed edits, cheaper than briefing a worker and reviewing a diff), or when a first free attempt failed twice.
- Measure it: the JOBROW ledger (`@.apps/civ-planet/state/art_swarm/jobrows.txt`) gives accept rate per machine; if a task kind is under about 30 % accepted, the retries cost more than drawing it by a composer or by hand. Say in the commit which route was chosen and why.

## THE FAILURE LADDER (JB 2026-12-30: "it's important" - this is for every free-worker job)
1. **Free workers**, and **rotate machines** before giving up: a model that fails on one machine (Mac, jb desktop, Windows box) is tried on another; model names differ per machine. Never the laptop for heavy work.
2. Only when every free try on every machine has failed: **a Haiku subagent** writes it.
3. Only if Haiku fails too: **you** write it yourself.
The same script judge decides at every step. A failure is reported, never hidden. Prefer a reusable tool over a one-off.
(`oc_job_op` does this by itself: machines from `_shared-lib/oc_machines.pdl`, then Haiku, same judge. `OC_JOB_FALLBACK=off` stops the Haiku step.)
