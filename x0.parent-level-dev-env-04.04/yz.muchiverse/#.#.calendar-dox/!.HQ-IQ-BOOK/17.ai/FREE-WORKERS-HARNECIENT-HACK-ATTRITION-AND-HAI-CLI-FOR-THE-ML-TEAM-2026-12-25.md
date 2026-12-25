# 🧠 Free Workers, the Harnecient Hack, the Attrition Model, hai-cli and cli-hq: one briefing for the ML team
*2026-12-25 · Claude (Sonnet 5.5) for the owner · built from five read-only research passes plus the files themselves · 🏷️ 📖 READ (a file says it) · 🔢 COUNTED (I ran a count) · 🧪 RAN (I ran it today) · 🎲 INFERENCE (mine, not a quote) · ❓ UNKNOWN*

> 🎯 **The one-sentence version.** A big model designs and reviews; **a free model drafts one small, specified piece; a deterministic harness judges it**; every judged attempt is a row; **over time the rows teach cheaper tiers (rules, FSMs, then our own small models) to do the same job**, so the outside model is needed less and less. That last part is the **attrition strategy**, the pattern is the **harnecient hack**, and the free workers are today's **bootstrap tier**.

---

## 1. 🗺️ The picture

```
  🧑 owner / 🤖 Claude (designer + reviewer)
        │  writes SPEC + HAND VALUES (the truth, computed first)
        ▼
  📝 TASK.txt  ──▶  🆓 free worker (cline · opencode on the Mac · kilo)  ──▶  📄 a file (data / small op / doc)
                                                                                 │
                                                       🧪 JUDGE = a script, not a model (build -Werror, awk, cmp hand values)
                                                                                 │
                                    ┌────────── PASS ──────────┐        ┌──────── FAIL ────────┐
                                    ▼                          │        ▼                      │
                        👀 a human/Claude reads every line     │   one repair round, then next model, then do it by hand
                        ✅ install + run the real harness case │
                                    │                          │
                                    ▼                          ▼
                       📒 a ROW per attempt (task kind · module · machine · model · seconds · verdict)   ← 🔴 mostly NOT written today (section 4)
                                    │
                                    ▼
          📈 accept-rate per (task kind × model)  ──▶  routing (rung 0) ──▶ templates (rung 1) ──▶ in-house model (rung 3)
```

## 2. 📖 Definitions (each with its source)

| Term | Meaning | Source |
|---|---|---|
| 🪤 **Harnecient hack** | Small or local models only **write plain text**; **deterministic app code does the routing, tools, files and verification**. Rules in the first statement: call the model as plain chat with no tools or schema; treat the reply as "text that may arrive wrapped in anything"; "the model never picks a tool. The app does."; tools write real files; **every step has a non-LLM fallback**. No one-line formal definition exists; this is the closest. 📖 | `1-1.HARNECIENT.SMOL/DAY_05_THE_HARNECIENT_HACK.txt`, `DAY_18`, `DAY_26` |
| 📊 Evidence for the hack | gemma 270m and 1b went from failing native tool calls to **9 of 9** passing when the harness picked the tool. 📖 | `DAY_26_THE_LOCAL_FALLBACK.txt` |
| ⚔️ **Attrition model** | "A war of attrition against needing an outside API": spend big-model tokens only on architecture and review; the house's own banks, weights and small local models take over **one narrow task family at a time**. KPI: **share of tasks served in-house per family, with API calls per family trending to zero**. Four parts: **TEARIT** (describe-then-decide), the **Concept Bank** (weighted nodes), **tomom** (a hand-built local LM, dormant), an **FSM** for the known and a **GOAP** planner for the unknown. 📖 | `NIGHT_30_THE_ATTRITION_MODEL.txt`, `17.ai/META-STRATEGY-...-2026-11-22.md` s.1 |
| 🪜 Tiers | rules → local Gemma on the Mac → a free API → a stronger paid model; start cheapest, escalate only on a **judged** failure. The **human is the reviewer, not a rung.** 📖 | META s.2 |
| 🎚️ Loss signal | **"The harness is the loss function."** PASS/FAIL, counts, Laplace weights `(reward+1)/(reward+punish+2)`. **Training is counting; no gradient descent, no GPU.** A tool call is credited only if the case passes more checks *with* it than *without*. 📖 | META s.3 |
| 🆓 **Free workers** | `cline` (free model, `$0.00`), `opencode` (free models; **runs on the Mac**, no login), `kilo --auto` on the desktop (5 to 10× slower). Scratch copies only, one job at a time, a script judges, a human reads every line. They are the **bootstrap tier**: "The tier must graduate... jobs move from cline to them [the in-house tiers]." 📖 | `.claude/skills/cline-free-worker/SKILL.md`, META s.8g |
| 💬 **hai-cli** | The owner's chat app, **BUILT**. Only a **launcher** lives in the house (`&.hq-apps/hai-cli`); the program is the separate repo `harnecient-hai` outside the house. Replies come from a **router and concept bank** (`r_greet`, `r_fallback`) with a confidence, **not a free-text LLM**. `/grade N` feeds a `TURN`/`GRADE` ledger and a calibration number (ECE). `/pack physics` teaches 22 concepts; `/act word = id` binds a word to an allow-list entry and **proposes** a command as text: hai never runs anything. Cases: hai_act 20, hai_pack_physics 21, hai_act_allow 33, hai_teach 54. 📖 | `16.game/presentations/HAI-CLI-FROM-THE-H-AI-MENU-VIDEO-2026-11-22.md`, decision log D221 |
| 🖥️ **cli-hq** | **Our own terminal window** so any CLI agent (including Claude Code and the free-worker CLIs) can run **inside the house** and the house can **read the screen and send keys** ("full control through the house"). Layers: `pty_op`, `vt_core` (own VT100 core in C), the khtpm window with tabs, a **screen text projection**. **BUILT** (commits f3e079001, f58e6ca09; cases cli_hq_pty, cli_hq_vt, cli_hq_win; pass counts ❓). Later steps (an agent loop `hai-dev`, a tiny trainable model) are **DESIGN ONLY**; the doc itself says llama2.c-style models "will not drive tools: attrition track". 📖 | `17.ai/CLI-HQ-OUR-OWN-TERMINAL-THEN-AGENT-THEN-TINY-MODEL-PLAN-2026-12-23.md` (stale: says "nothing built") |
| 🔬 **tomom** | A hand-built LLM in C (`#.Z.HUMAN_LLM/3.stage.llm.tomom...`): weights are readable text; trained loss 2.488 → 2.468, **barely under the uniform baseline**; the chatbot "scores from vocab". A toy, dormant since August, **no harness case**. 📖 | the 2026-08-01 debug note, NIGHT_30 ("nothing real to learn from") |

## 3. 🔗 How the pieces relate (🎲 my reading; no single doc states it in one sentence)

1. 🪤 **The harnecient hack is the *pattern*.** The worker fills the same role the small model plays in the hack: it **talks or drafts; the harness picks, judges and writes**. Nothing a worker says is trusted ("its own 'verified' is not evidence").
2. ⚔️ **Attrition is the *strategy and the KPI*.** The free workers are tier 3 of the ladder today. Every task family should show a falling share served by workers and a rising share served by rules/FSM/in-house models.
3. 💬 **hai-cli is the *human-facing interface and the first in-house router***: it already routes by a bank and reports confidence, and the owner's stated aim is "training hai-cli in house, tomom, attrition model" so jobs get done through FSMs and harnesses (📖 `17.ai/SMALLER-MODULES-AND-IN-HOUSE-ATTRITION-PLAN-2026-12-22.md`).
4. 🖥️ **cli-hq is the *place an agent runs inside the house*.** Once agents run in it, the house can see screens and keys: a **future** source of rows. It logs nothing as training rows today.
5. 🧰 **The plan that ties them (rungs, all 📖 DESIGN):** 0 route by **measured accept rate** from a job ledger (`JOBROW | date | task_kind | module | machine | model | seconds | verdict | judge | tokens`) → 1 **template composers** with no model → 2 **hai-cli drives the loop** (ask tomom for a spec line, compose, judge, install or retry; every verb an op) → 3 **train tomom on accepted rows only** (human-reviewed promotion) → 4 **drop the outside model per task kind**.

## 4. 📒 The data that exists (🔢 COUNTED by the research pass; read this before planning training)

| Ledger | Path | Rows | Verdict |
|---|---|---|---|
| Worker score ledger | `#.desktop/cline_scores.txt` | **5** (3 fails) | far too small |
| Tool log | `&.widgits/concept-bank/state/tool_log.txt` | **15**, first rows tier `paid_api`, tokens **0 = not measured** | far too small; gitignored; cap 2000 |
| Router bank entries | `&.widgits/_shared-lib/harness/bank-work/` | 32 files, weights hand-seeded 0.5 | no real attempts logged |
| Harness results | 1,441 result files, 165,310 lines (about 132 k PASS / 5.4 k FAIL) | | **assertions, not (context, op, outcome) decision rows** |
| Concept-bank data | spokes 81 files, masters 17, games 23, chem 10 | about 890 lines | knowledge, not outcomes |
| Bank sidecars | 721 for 773 cases | | **688 are auto-seeded keyword guesses** |
| ✅ **The swarm runner** | `oc_job_op` (the op that runs the Mac opencode jobs) | **now writes `#.desktop/jobrows.txt`** (2026-12-25, `JOBROW | utc | oc_job | job | machine | model | seconds | verdict | judge | na`, capped 2000 to 1500; case `oc_job_jobrow` 10 of 10). Before that, 🔢 0 mentions of any ledger. | **from now every attempt leaves a row; rows before 2026-12-25 are only in the module-map doc table** |

🧮 **Net:** there is **no sizable verified dataset yet**. The roadmap itself says only 7 rows were verified and 1 of 20 routes had an A/B result. The first, cheapest, highest-value ML task is **to start recording**.

## 5. 🚦 Rules that bind the ML team (📖 all)
- ✅ **Only harness-generated, verified rows are training data.** Session transcripts are not.
- 🔒 **Never** wallets, chat history, `xyzfs/users` or `user/*` branches as data. **Verified rows do not leave the house**; ship only signed receipts and hashes. Releasing trained weights is a separate owner decision.
- 🆓 **Free models only**; no paid credits unless the owner names one specific job. Never loop to a 429.
- 👤 **Promotion is human-reviewed. Auto-promotion is never built.** A model **describes in one fixed line** (`TARGET | STRENGTH | REASON`) and **never sets a number**; real code maps strength to a weight change through a fixed table.
- 🧪 **A harness case never touches the network.** A fixture a worker writes is not an oracle: count against a saved real response.
- 🚫 **No Python in the repo** (C, pal and pdl only). Heavy work niced, one job at a time, offloaded to the Mac.
- 🔑 Never print keys or `~/.cline` settings.

## 6. 🧭 What the ML team should do first (🎲 my recommendation, in order)
1. ✅ **DONE 2026-12-25: every free-worker attempt writes a `JOBROW`** (`oc_job_op`, case `oc_job_jobrow` 10/10, first row-writing run still to come). Tokens are `na` (not measured), never 0. The first attempt to have a free worker add it FAILED (my recipe named the output like the input, so the runner deleted the input; the draft rewrote the program with a changed command line) and I wrote the 27 lines by hand: the case, not the worker, is the judge.
2. 🎯 **Pick ONE task family with a cheap, locked judge and run it at volume.** Candidate: *data modules for the 10-minute terumon loop* (`16.game/TEN-MINUTE-LOOP-...`): 5 jobs are running today, each with an awk/hand-value judge that **was itself tested against planted errors**.
3. 📊 **Report accept rate per (task kind × model)** weekly; **route by it** (rung 0). Already visible today: the first model of the recipe list returned nothing on 3 of 3 jobs; the second accepted.
4. 🧱 **Template composers (rung 1):** for families where the output is a fixed row shape (species rows, mushroom rows), a composer with no model can already pass the judge. That is the first true *attrition*: a rules tier that replaces a worker.
5. 🧠 **Only then** consider a tiny model, trained on **accepted rows only**. Hardware reality: AMD Vega iGPU here, Radeon 560X on the Mac, no NVIDIA, so about 10 M parameters on CPU or LoRA on ≤1 B models. The roadmap calls a general in-house coding model **likely infeasible** on this hardware. Target a **graded classifier or a one-line spec composer**, not a chatbot.
6. 🏃 **Give hai-cli the router.** Let it choose the next job and model from the accept-rate table, with the human review step intact.

## 7. ❓ Open decisions (📖 from the docs, still unanswered)
- Is **"Harnecient" the name of the router-and-judge layer or only of the h-ai relay**? (AI roadmap s.7)
- The official tiers: which Gemma sizes and which APIs? A **graduation threshold** (how many verified rows, what accept rate) and a worker **replacement policy** do not exist.
- The softmax confidence rule (T=0.12) needs an owner yes; the gap margin is 0.45 in one section and 0.40 in another (docs disagree).
- Token cost per task is **unmeasured** (every logged row says tokens 0); the 0.29 cost ratio is an **estimate**.
- Where the corpus format and the tomom pipeline live for a model track; whether a Claude Code or CLI agent really runs inside cli-hq (no evidence read).

## 8. 🗂️ File map
`1-1.HARNECIENT.SMOL/DAY_05_THE_HARNECIENT_HACK.txt`, `NIGHT_30_THE_ATTRITION_MODEL.txt`, `DAY_20_THE_VISION.txt` · `17.ai/META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md` · `17.ai/TEACHING-CLINE-TO-MAKE-THINGS-AND-CONCEPT-BANKS-DESIGN-2026-12-08.md` · `17.ai/SMALLER-MODULES-AND-IN-HOUSE-ATTRITION-PLAN-2026-12-22.md` · `17.ai/CLI-HQ-OUR-OWN-TERMINAL-THEN-AGENT-THEN-TINY-MODEL-PLAN-2026-12-23.md` · `.claude/skills/cline-free-worker/SKILL.md` (the job log) · `&.widgits/_shared-lib/cline_kit/RULES.md` and `jobtypes.pdl` · ops `oc_job_op`, `cline_job_op`, `cline_judge_op`, `selfplay_op`, `tool_log_op`, `tool_ab_op`, `tool_score_op`, `harness_bank_op` · `&.hq-apps/hai-cli`, `&.hq-apps/cli-hq`.

## 9. 📈 The first measured accept-rate table (🧪 RAN, one session, 2026-12-25; reconstructed by hand from the runner output for the first 8 jobs, then from the ledger)
| Model (opencode, free, run on the Mac) | Attempts | Accepted | Failed | Why it failed |
|---|---|---|---|---|
| `iceman-free` | 9 | **7** | 2 | judge (1 data rule, 1 my recipe fault) |
| `big-pickle` | 2 | 1 | 1 | judge (my recipe fault) |
| `deepseek-v4.1-flash-free` | 1 | 0 | 1 | judge (my recipe fault) |
| `hy4-flash-free` | 1 | 0 | 1 | judge (my recipe fault) |
| `subq-savant-1.4-free` | 5 | **0** | 5 | wrote no file every time |
🧮 **How to read it:** 9 jobs, 18 attempts; **8 modules accepted** by a free worker (each after a human read the code), 1 job failed (the JOBROW writer, my recipe fault). The JOBROW ledger has been live since the rebuild: its first three rows (all `accept`, machine `mac`, 61, 24 and 269 seconds) are the first rows the model could train a router on. **Sample size warning: 18 attempts is far too few to call a ranking final**, and the "recipe fault" failures are mine, not the models'. Rung 0 of the plan (route by measured accept rate) is now possible: the next change to make is to reorder every recipe's model list by this table, which is what already took the second batch from 2 and 3 attempts per job to 1.
🧱 **What is still missing for a trainable set:** a task-kind column (today the job name stands in for it), tokens (`na`), and the reviewer verdict (a human read the code and found holes in all 3 worker-written ops, but only the judge verdict is in the row). Proposal: add `reviewed=clean|fixed|rejected` as a later, human-written row type, never an automatic one.
