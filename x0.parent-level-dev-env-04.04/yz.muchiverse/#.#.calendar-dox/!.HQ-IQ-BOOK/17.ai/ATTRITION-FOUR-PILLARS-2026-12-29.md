# Attrition: four pillars, proven or not (JB typed, 2026-12-29: "start proving attrition have 4 different pillars: distillation models, fsm, rl, attention")

Goal: show, with numbers, that something we own takes over a job an outside model or a hand rule does today.
First job for all four, so results compare: **route an everyday request to the right house tool** (today's holder: the hand router, tool_score_op).

| pillar | what it is here | team | first step |
|---|---|---|---|
| Distillation | an outside model labels examples; a small model of ours learns from verified labels only | Luna's Q team (jb; Mac for heavier runs) | rows -> learner -> held-out score |
| FSM | a state machine over words and dialog state, data rows, no weights | Luna's Q team | states and transitions as .pdl, scored |
| RL | weights or choices updated from reward = harness verdict (bandit first) | Selah's soldiers (Windows) | bandit over the existing rankers, reward from labelled rows |
| Attention | a tiny attention scorer written in C, trained on this CPU | Selah's soldiers (Windows) | word-to-tool attention, seeded from the bank |

## Rules (a result that breaks one is not a result)
1. Before any run, write the pass bar: beat the hand router on a blind held-out set by a stated margin, with n and the test used.
2. The held-out set is written by someone who has NOT seen the job descriptions or training rows, then frozen and hashed. No tuning on it. Each rerun of an idea needs a fresh set or says it reused one.
3. Record every run with bench_op (skill agent-benchmarks), passes and failures alike. A negative control (shuffled labels) must collapse.
4. Only harness-verified rows train anything. Made-up data only: no owner speech, no private text, no lore, no request log.
5. C, .pdl and pal only in the house. No Python in the repo.
6. "Learning" is claimed only when a later version beats an earlier one on a set neither saw.

## Where it stands at the start (read from earlier rounds, not rerun here)
Hand router holds the job. A learned linear router failed (53/62 vs 60/62). gemma3:270m as chooser failed (14/62; later answers "yes" 39 of 40). No learning has been shown.
