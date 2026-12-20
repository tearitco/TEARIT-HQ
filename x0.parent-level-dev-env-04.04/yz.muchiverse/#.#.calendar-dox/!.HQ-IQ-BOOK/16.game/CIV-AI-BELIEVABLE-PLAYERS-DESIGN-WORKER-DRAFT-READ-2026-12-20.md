# Civ believable-AI design (free-worker draft, READ IN FULL by me 2026-12-20, cite-judged)

Status: DESIGN. Grounded in the existing rival (civ_op candidates, RULE rows). Every personality multiplier is a GUESS until harness runs tune it; scientist and trader need research and trade verbs first. Next: build the personality percent rows + a harness check per section 11 (14 hand-computed checks).

# DESIGN-ai.md - Believable AI players by the house AI standards

Status: DESIGN draft, read-only. Nothing here runs. Labels used below: GROUNDED (a row or sentence exists in the given files), GUESS (my invented name, number or shape - tune or discard it), RISK (an honest gap). Sources read: `gap_plan.md`, `harness_brain.md`, `meta_strategy_head.md`, `rules_as_ops.md`, `civ_candidates.c.txt`, `civ_rules.pdl`.

The one-line thesis: a believable rival is not a smarter blob of code, it is a **player of verbs** that sees only what a player sees, scores only the legal candidates it can enumerate, keeps its memory as a projection of the ledger, writes one explainable row per decision, and gets its personality, difficulty and goal weights from data that a harness tunes. A language model, if it appears at all, may describe - it may never choose.

---

## 1. The rival is a player of verbs scored over legal candidates

GROUNDED: the rival already enumerates candidates and takes the highest positive score. The candidate kinds in `civ_candidates.c.txt` are: found a city (score `aiw_found`), build in a city (score `aiw_build`, the build target chosen by `ai_cities`), attack (score = the exact win chance in per mille, gated by `attack_min_pm`), capture an empty enemy city (score `aiw_capture`), and move/explore (score from `aiw_explore`, `explore_pct`, `unseen_at` and `aiw_walk`). The pick loop keeps the first candidate on a tie because the comparison is strict `>`.

The design generalises this, it does not replace it:

- **Enumerate legal candidates only.** The list is produced by the same legality checks a human move uses (`mp_ok_move`, `in_map`, stack limits, `found_ok`, `win_pm`). A candidate that a human could not play must never be generated. The op already treats an illegal chosen action as a bug and exits 5 rather than patching the state.
- **Score, do not script.** Every candidate gets an integer score; the best positive score wins. No `if leader == "warmonger" then attack` branches. Behaviour differences come only from weights.
- **The same verbs for the human and the rival.** The rival appends the normal verb rows; it is not a second rule engine.
- **Closed domain, honest limit.** Hand-tuned weights choose among an enumerated set of verbs; they do not write novel plans. That is exactly the house's stated target for narrow in-house agents.

What is legal today is a small verb set: found, build, move, attack, capture (capture is executed as a move into an empty enemy city). Anything the design wants beyond that (research, trade, diplomacy, roads) needs the verb built first, as an op.

---

## 2. Personality as data (builder, warmonger, trader, scientist)

GROUNDED: personality is a weight table per leader, not code; difficulty is also data. The cleanest house shape is the one `explore_pct` already uses: a **percent multiplier on a base weight**, so the base stays the real `aiw_*` row and the personality is one more number.

`effective = base_weight * ai_pct_<personality>_<goal> / 100` (integer, truncating - the same arithmetic as the explore score).

Base weights (GROUNDED, existing rows): found 100, explore 4, walk 1, build 20, capture 900; attack is the per-mille win chance, gated per difficulty.

**GUESS: the personality matrix (every multiplier below is invented for this draft; only the base column is grounded).**

| Goal (base) | builder | warmonger | trader | scientist |
|---|---|---|---|---|
| found (100) | 120 | 80 | 100 | 100 |
| build (20) | 150 | 80 | 120 | 110 |
| explore-unseen (4) | 100 | 100 | 120 | 130 |
| walk (1) | 100 | 100 | 100 | 100 |
| capture (900) | 450 | 1350 | 270 | 180 |
| attack gate (pct of `attack_min_pm`) | 130 | 80 | 140 | 150 |

Effective weights at normal difficulty, `explore_pct` 100 (hand arithmetic, integer division):

| Goal | base | builder | warmonger | trader | scientist |
|---|---|---|---|---|---|
| found | 100 | 120 | 80 | 100 | 100 |
| build | 20 | 30 | 16 | 24 | 22 |
| explore-unseen | 4 | 4 | 4 | 4 | 5 |
| walk | 1 | 1 | 1 | 1 | 1 |
| capture | 900 | 450 | 1350 | 270 | 180 |

Read the matrix as intent: the builder settles and improves cities, the warmonger hunts and takes them, the trader leans on exploration and city economy, the scientist explores widest and disdains war. The numbers are placeholders; the harness tunes them (section 8).

Honest gap: the **scientist** has nothing to research because rivals research nothing today, and the **trader** has no trade verb enumerated. Until those verbs exist, both personalities act only through the verbs that exist (mostly build and explore). Their tables are aspirational, not testable yet.

---

## 3. Difficulty as data

GROUNDED: difficulty is already entirely RULE rows; nothing in the agent branches on the level name. The real table (all GROUNDED from `civ_rules.pdl`):

| Difficulty | agent_actions | attack_min_pm | rival_shield_add | rival_settlers | human_warriors | content citizens | terminal year |
|---|---|---|---|---|---|---|---|
| easy | 3 | 900 | 0 | 0 | 1 | 6 | 2100 |
| normal | 6 | 600 | 0 | 0 | 0 | 4 | 2060 |
| hard | 8 | 500 | 1 | 1 | 0 | 2 | 2020 |

The design rule: difficulty changes **how many actions, how bold an attack, what bonuses, and how much information/forgiveness** - never the rule code. hard versus normal is hand-computable: +2 actions, -100 on the attack threshold (it attacks at a lower win chance), +1 shield a turn in each rival city, +1 starting settler, -2 content citizens, -40 terminal year.

A second, sharper difficulty lever is information: easy could let the rival keep a shorter memory or a smaller sight, hard a longer one. That is a data row too (a per-difficulty memory horizon, GUESS name), and it must stay symmetric with the fog the human gets or it becomes map hacking.

---

## 4. The same fog of war; memory as a derived projection

GROUNDED: a unit or city sees `sight` tiles (Chebyshev) and **remembers**; the rival plays by the same fog as the human (no map hacking); its memory of last-seen enemy positions is a **derived projection**.

How the design keeps it honest:

- **Sight is the only stored fact.** `RULE | sight | 1` plus the unit and city positions in the ledger. The visible set is computed, never stored.
- **Memory is a fold, not a map.** `memory(civ, turn) = fold over ledger rows: sightings add, and a tile is stale after a horizon`. It is recomputed from the ledger each turn and thrown away. It is never a mutable hidden map the AI can peek into.
- **The AI reads memory, never `W`'s hidden truth.** Attack targets are adjacent, and adjacent is always within `sight` 1, so today's agent literally cannot attack what it cannot see; explore score already reads `unseen_at`, i.e. fog.
- **Stale memory is allowed to be wrong.** A remembered enemy position may be empty when the rival arrives; it re-checks on arrival with the normal legality code. This is the believable behaviour (it reacts to what it last saw), not a cheat.
- **No information asymmetry from difficulty** unless it is a declared RULE row and is shown in the panel.

---

## 5. Explainable AGENT rows (the ledger)

GROUNDED: every decision is logged so it is explainable and replayable, in the built row shape `AGENT|civ<N>|<verb>|<id>`.

The ledger rows this design touches:

- **AGENT** - one per action, built: `AGENT|civ2|found|u17`, `AGENT|civ2|build|c3`, `AGENT|civ2|move|u17`, `AGENT|civ2|attack|u9`, and capture logs as `move` because it is a move into the city (ids illustrative, format GROUNDED).
- **DEC** - the richer decision row, built in the hq apps: `DEC|unix|stamp|actor|state|action|target|outcome`, with no `why` or `score` column yet. The design wants the score and the why added later; today the gap between the actor's score and the measured weight is the signal, and it is not yet written down.
- **EVENT** - the game's own event line `EVENT|ts|actor|verb|target|at`, appended by the verb op.
- **PH** - the harness result row `PH|run|game|name|phase|verdict|ms|pass|fail|why`, so a step list's outcome is a judged row, not an opinion.
- **A promise row (GUESS shape)** - when diplomacy exists, a kept or broken promise is a row carrying the personality roll, so "it broke its word" is replayable: `DIP|civ|other|promise|broken|roll`. GUESS: the row name and fields.

Rule: an AI decision that is not a row did not happen. The panel and the memory are projections of these rows.

---

## 6. Goals as small state machines (FSM/GOAP)

GROUNDED: the goals are expand, defend, tech, wonder, war, each a small state machine over the same verbs, and the harness scores a goal by outcome rows (cities, score, turns survived).

Design:

- **One tiny FSM per goal**, 3-4 states, each state just a filter over the candidate list (e.g. war: `gather` -> `strike` -> `take` -> `gather`). A transition is a deterministic condition on derived state, not a hidden counter.
- **The FSM state is a projection**, recomputed from the AGENT/DEC rows each turn (a fold), never a separate stored variable. If two states could match, the tie is broken by a declared order in data.
- **The personality chooses which goal's candidates are boosted**, via the weight table, not by hard-wiring a goal to a leader.
- **The harness scores goals by outcome**, not by whether the AI "looked smart": cities founded, score, turns survived, units lost. A goal whose runs do not beat a control run gets a lower weight.

GUESS rows (invented names and numbers, tune them):

```
# one row per goal state machine (GUESS: names, states and order)
GOAL | expand | see | settle | garrison
GOAL | defend | watch | respond | hold
GOAL | war    | gather | strike | take
GOAL | tech   | idle            # blocked: the rival has no research verb
GOAL | wonder | idle            # blocked: no building/wonder system for rivals
```

Tech and wonder are listed as blocked on purpose: a state machine with nothing to do is a lie unless it is labelled.

---

## 7. Every AI rule is an op (D92: pure module + CLI op + RULE rows + registry row + harness case + event page)

GROUNDED: no native rules, all ops, forever; one rule = a pure module + a CLI op + RULE rows in data + a registry row + a harness case + an event page.

The AI follows the same five-part shape, using only names that exist:

| Part | This design | Grounding |
|---|---|---|
| pure module | an integer-only scorer: (state rows, candidate rows, weight rows) -> ranked rows + a chosen row; no files, no clock, no `rand()` | the pure-module rule |
| CLI op | `civ_op` - the agent turn already lives in the civ op | `civ_rules.pdl` line 1 names `ops/civ_op.c`; the error text is `civ_op: ...` |
| RULE rows | every weight, percent, gate and horizon in `civ_rules.pdl` | `civ_rules.pdl` |
| registry row | one COMMAND block in `event_commands.registry.pdl` so the op appears in events-hq and Blueprintz | `rules_as_ops.md` section 2 |
| harness case | a case beside the op with hand-computed expectations and a sabotage proof | `rules_as_ops.md` |
| event page | `@.apps/<app>/events/<rule>/event_pkg/pages/page_1/` naming the op | `rules_as_ops.md` section 2 |

Determinism (required): integers only, no float, no clock, no `rand()`. The personality roll and any tie-break randomness use a **seeded die keyed by `seed` and `tick`**, so a replay of the same inputs gives the same rows.

---

## 8. Tuning from harness runs only

GROUNDED: weights are tuned from harness-generated runs only (no outside data, no hand-set numbers by a model).

The loop, using what already exists:

1. An actor writes a phase table (a story in data): `GAME`, `INIT`, `PHASE`s with `DO` verb rows and at least one expectation row.
2. `playthrough_op run` plays it on a scratch copy; the harness, not the actor, says what happened.
3. The RESULT ledger keeps a PH row; the bank updates a Laplace weight per phase.
4. Weights rank phases for the next goal in words; a personality table is tuned by comparing runs that differ in one multiplier.

Rules that keep it honest: the tuning signal is a harness verdict, never a model's opinion; a proposal that cannot state an expectation is refused; promotion of a high-weight plan into a default is still a human-reviewed act. Training is counting (reward/punish), not gradient descent - there is no GPU here.

A/B discipline: change **one** multiplier, run both tables, keep the change only if the outcome rows improve and the control run does not. A weight nobody has broken in a run is a guess.

---

## 9. Where a language model may only describe

GROUNDED and strict:

- **Describe only.** A model may turn derived state into a fixed one-line text (a diplomacy line, an advisor comment), in a fixed format, judged by a script, stored as text rows. It never chooses a verb and never sets a number.
- **No free classification.** The attrition format is one fixed line `TARGET: ... | STRENGTH: high|medium|low | REASON: ...`; the model fills it, a real table maps strength to a weight delta, a human reviews. (The example line contains pipes, so it is shown here as prose, not as an evidence line.)
- **Or choose among enumerated ids.** In the harness-brain tier, a small model may only pick which phase ids to include and in what order, never free text, so its output is always a syntactically valid table.
- **Fixed shape because free text is unjudgeable**, and a harness case never touches the network.
- **No private data in a prompt**, ever (wallets, chat, `xyzfs/users`, `user/*`).

So the model is a narrator or a menu-chooser, never the player.

---

## 10. Concrete data rows (house .pdl style)

Rows reuse existing types where possible. Every invented number is GUESS.

```
# ---- personality multipliers (GUESS): percent of the base weight, the same shape as explore_pct.
# base weights are the existing rows: found 100, explore 4, walk 1, build 20, capture 900.
RULE | ai_pct_builder_found | 120
RULE | ai_pct_builder_build | 150
RULE | ai_pct_builder_capture | 50
RULE | ai_pct_builder_attack | 130
RULE | ai_pct_warmonger_found | 80
RULE | ai_pct_warmonger_build | 80
RULE | ai_pct_warmonger_capture | 150
RULE | ai_pct_warmonger_attack | 80
RULE | ai_pct_trader_found | 100
RULE | ai_pct_trader_build | 120
RULE | ai_pct_trader_explore | 120
RULE | ai_pct_trader_capture | 30
RULE | ai_pct_trader_attack | 140
RULE | ai_pct_scientist_found | 100
RULE | ai_pct_scientist_build | 110
RULE | ai_pct_scientist_explore | 130
RULE | ai_pct_scientist_capture | 20
RULE | ai_pct_scientist_attack | 150

# ---- which leader is which personality (GUESS: key name and the 0..3 code)
RULE | civ_1_personality | 0     # builder
RULE | civ_2_personality | 1     # warmonger
RULE | civ_3_personality | 2     # trader
RULE | civ_4_personality | 3     # scientist

# ---- the memory horizon (GUESS): turns a sighting stays in the projection before it is stale
RULE | ai_memory_horizon | 15

# ---- existing rows the design leans on (GROUNDED, unchanged)
RULE | sight | 1
RULE | ai_cities | 2
RULE | default_diff | 1
```

Example ledger rows (format GROUNDED; the ids and values are illustrative):

```
AGENT|civ2|found|u17
AGENT|civ2|build|c3
AGENT|civ2|move|u17
AGENT|civ2|attack|u9
AGENT|civ2|move|u9          # capture is a move into an empty enemy city
DEC|1797000000|2026-12-20T12:00|rival2|war|attack|u9|hit
```

---

## 11. Harness checks with hand-computed expected values

Each check is designed so a sabotaged clause changes the answer. Move score = `(aiw_explore * explore_pct / 100) * unseen + aiw_walk`, plus `aiw_walk` again for a settler with no city; all arithmetic is integer and truncating, from `aiw_explore` 4 and `aiw_walk` 1.

| # | Scenario | Hand-computed expected |
|---|---|---|
| 1 | move, explore_pct 100, unseen tile | 5 = (4*100/100)*1 + 1 |
| 2 | move, explore_pct 100, seen tile | 1 = (4*100/100)*0 + 1 |
| 3 | move, explore_pct 70, unseen tile | 3 = (280/100)*1 + 1 |
| 4 | move, explore_pct 150, unseen tile | 7 = (600/100)*1 + 1 |
| 5 | move, explore_pct 130, unseen tile | 6 = (520/100)*1 + 1 |
| 6 | settler, no city, seen tile | 2 = 0 + 1 + 1 |
| 7 | found vs build vs move, no enemy adjacent | found wins: 100 > 20 > at most 7 |
| 8 | attack win chance 850, normal vs easy | normal: candidate at 850 (850 >= 600); easy: none (850 < 900) |
| 9 | attack win chance 600 vs a move score 5, normal | attack wins: 600 > 5 |
| 10 | capture 900 vs attack 850 | capture wins: 900 > 850 |
| 11 | two move candidates both score 5 | the first in scan order (d = 0 before d = 1) because the comparison is strict `>` |
| 12 | actions per turn, ten always-legal positive candidates | exactly 3 / 6 / 8 on easy / normal / hard |
| 13 | a hard rival city vs a normal one | +1 shield a turn (rival_shield_add 1), and hard starts +1 settler |
| 14 | a rival and an enemy two tiles apart, sight 1 | no attack candidate is generated (the enemy is not adjacent, hence not visible) |

Sabotage plan: flip `>=` to `>` in the attack gate (check 8 must go red), drop the settler bonus (check 6), reverse the tie-break (check 11), change one explore_pct row (checks 3-5), and change `agent_actions` (check 12). A check that cannot go red is not a check.

---

## 12. What is derived and never stored

Per the house rule that the ledger is the only authority and every other file is a declared projection, the AI stores **no hidden state**:

- the visible set and the fog (from positions + `sight`);
- the memory of last-seen enemies (a fold over the ledger, with a horizon);
- the candidate list, every candidate score, the effective personality weights, and the chosen candidate (recomputed each action);
- the goal FSM state (a projection of the AGENT/DEC rows);
- worked tiles and terrain yields (a pure function of the map and city rows - nothing here is stored);
- the score, the panel rows, the tooltip and advisor text;
- the path or position of any remembered unit beyond what the ledger recorded.

Only these are stored: the RULE/CONFIG rows (`civ_rules.pdl`), the CONFIG of the game (`play.pdl`), the ledger itself, and the harness bank weights. Everything a player or an AI looks at is regenerated from those.

---

## 13. What a panel or screen shows

The right-hand panels read a per-game CONFIG, and every field below is a projection of the ledger (GROUNDED: right-hand panels, status panel, jump bar; GUESS: the exact fields).

An **AI panel** for the current rival shows:

- difficulty and personality (a name, from data);
- the active goal and its FSM state (expand / settle, war / strike ...);
- the top candidates as rows `verb | target | base | pct | effective`, ranked, with the chosen one marked;
- the memory overlay: how many remembered enemy tiles are fresh vs stale (never the true positions of unseen units);
- a preview of the AGENT row that will be appended, and the DEC row if the app has one.

On the board, the fog is drawn as a projection: explored-but-not-visible tiles dimmed, remembered enemy markers aged by the horizon. The panel must never reveal a unit the player's civ cannot see; a spectator mode may show a rival's memory, but the rival's own play never reads the human's hidden state.

---

## 14. Evidence

EVIDENCE | gap_plan.md | The AI is a PLAYER OF VERBS: it enumerates legal candidates
EVIDENCE | gap_plan.md | scores them with weights that are DATA
EVIDENCE | gap_plan.md | PERSONALITY = a weight table per leader (builder, warmonger, trader, scientist), not code. Difficulty = which information and bonuses the AI gets, also data.
EVIDENCE | gap_plan.md | the AI plays by the SAME fog of war (no map hacking), has memory (last seen enemy positions as a derived projection)
EVIDENCE | gap_plan.md | GOAP/FSM layer: goals (expand, defend, tech, wonder, war), each a small state machine over the same verbs
EVIDENCE | gap_plan.md | weights are tuned from harness-generated runs only (no outside data, no hand-set numbers by a model).
EVIDENCE | gap_plan.md | A language model, if any, only DESCRIBES (a diplomacy line, an advisor comment) from the derived state in a fixed format; it never chooses a verb or a number
EVIDENCE | gap_plan.md | ONE RULE = a pure module + a CLI op + RULE rows in data + a registry row + a harness case + an event page (house rule D92
EVIDENCE | gap_plan.md | LEDGER = the only authority; every panel, sprite, jump row and score is a PROJECTION regenerated from it
EVIDENCE | civ_candidates.c.txt | int sc = (rule("aiw_explore") * rule_civ(W->civid[civ], "explore_pct") / 100) * unseen_at(W, civ, u->x + DX[d], u->y + DY[d]) + rule("aiw_walk");
EVIDENCE | civ_candidates.c.txt | if (pm >= rule_diff(W->diff, "attack_min_pm"))
EVIDENCE | civ_candidates.c.txt | int acted = 0, lim = rule_diff(W->diff, "agent_actions");
EVIDENCE | civ_candidates.c.txt | if (u->kind == 0 && ncity_of(W, civ) == 0) sc += rule("aiw_walk");
EVIDENCE | civ_candidates.c.txt | int want = ncity_of(W, civ) < rule("ai_cities") ? 0 : 1;
EVIDENCE | civ_candidates.c.txt | fprintf(stderr, "civ_op: agent chose an illegal action (%s): a bug\n", msg);
EVIDENCE | civ_candidates.c.txt | if (found_ok(W, u)) { out[n++] = (Cand){ rule("aiw_found"), 0, u, NULL, 0, 0 }; }
EVIDENCE | civ_rules.pdl | # fog: a unit or city sees this many tiles in every direction (Chebyshev), and remembers
EVIDENCE | civ_rules.pdl | explore_pct = how eagerly the rival agent explores (100 = the base weight aiw_explore)
EVIDENCE | civ_rules.pdl | # the rival agent: it attacks when the exact win chance (per mille, the manual's formula) reaches the difficulty row; it walks into an empty enemy city at aiw_capture
EVIDENCE | civ_rules.pdl | rival_shield_add: extra shields a turn in every city of an agent civ
EVIDENCE | civ_rules.pdl | rivals research nothing (STOPGAP: the basic agent has no research verb yet)
EVIDENCE | harness_brain.md | The actor does not need to be trusted: its proposal runs on a scratch copy, the harness (not the actor) says what happened, and only a measured weight is kept.
EVIDENCE | harness_brain.md | T1/T2 (a small model as a chooser among enumerated verbs, tomom) would only choose which phase ids to include and in what order, never free text
EVIDENCE | harness_brain.md | score is what the actor believed when it chose, WEIGHT is measured; the gap between them is the signal.
EVIDENCE | rules_as_ops.md | The owner's ruling (D92): **no native rules, all ops, forever, always, no exceptions**: that is how harnesses and AI can score reuse in FSM and tool calls.
EVIDENCE | rules_as_ops.md | RULE rows, part of the rules hash, so a changed number is a different game and replay refuses a forged run.
EVIDENCE | rules_as_ops.md | derived from the ledger; never read back as input.
EVIDENCE | rules_as_ops.md | A harness case that can fail sits beside every op
EVIDENCE | rules_as_ops.md | a rule op APPENDS rows; every other file is a declared PROJECTION, CONFIG or PREFERENCE.
EVIDENCE | meta_strategy_head.md | A **tool choice** is a score over the known ops.
EVIDENCE | meta_strategy_head.md | is counting: reward and punish per phase or per (context, op) pair. No gradient descent, no GPU.
EVIDENCE | meta_strategy_head.md | Fixed-shape, one-line outputs: cheap and machine-judged. Free text is expensive and unjudgeable.
EVIDENCE | meta_strategy_head.md | hand-tuned weights and attention choose among an ENUMERATED set (verbs, phases, templates) in a closed domain. They do not write novel code.
EVIDENCE | meta_strategy_head.md | it never classifies freely and never sets a number

---

## 15. Findings

FINDING | AI | The rival is a player of verbs that enumerates legal candidates, scores them with data weights, and appends the same rows a human would.
FINDING | AI | Personality is a weight table per leader and difficulty is data, so behaviour differs by numbers, never by code branches.
FINDING | AI | The rival plays under the same fog of war with no map hacking, and its memory of last-seen enemies is a derived projection.
FINDING | AI | Goals are small state machines over the same verbs, scored by harness outcome rows rather than by how smart the AI looks.
FINDING | AI | A language model may only describe derived state in a fixed format or choose among enumerated ids, never choose a verb or set a number.
FINDING | AI | Because sight is 1 and attacks are only adjacent, every attack target is visible, so the current agent cannot attack what it cannot see.
FINDING | VERB | The enumerated verbs today are found, build, move, attack and capture, with capture executed as a move into an empty enemy city.
FINDING | VERB | An illegal chosen action is treated as a bug: the op prints a message and exits 5 instead of patching the state.
FINDING | ROW | The AGENT ledger row is AGENT|civ<N>|<verb>|<unit-or-city id>, one per action, so every decision is explainable and replayable.
FINDING | ROW | The richer DEC row exists in the hq apps but has no score or why column yet, so the belief-versus-measured gap is not written down today.
FINDING | ROW | The harness result ledger keeps a PH row, so a step list's outcome is a judged row and not an opinion.
FINDING | RULE | Every AI number is a RULE row in civ_rules.pdl, part of the rules hash, so a changed weight makes a different game and a forged replay is refused.
FINDING | RULE | The explore score already multiplies a base weight by explore_pct, so personality can reuse that exact per-civ percent shape.
FINDING | RULE | An attack is a candidate only when its exact per-mille win chance reaches the difficulty row: 900 easy, 600 normal, 500 hard.
FINDING | RULE | The action budget is the difficulty row agent_actions: 3 easy, 6 normal, 8 hard.
FINDING | RULE | The personality multipliers are GUESS rows until harness runs tune them; only the row shape and the base weights are grounded.
FINDING | RULE | Determinism requires a seeded die keyed by seed and tick for any personality roll, never rand().
FINDING | DERIVED | Fog, memory, the candidate list, every score, the best pick and the effective personality weights are recomputed each action and never stored.
FINDING | DERIVED | Worked tiles, terrain yields and the score are pure functions of the ledger fold, so none of them is stored.
FINDING | DERIVED | The goal FSM state is a projection of the AGENT and DEC rows, not a separate mutable variable.
FINDING | DERIVED | The actor's score is what it believed while the harness WEIGHT is measured, and the gap between them is the training signal.
FINDING | CHECK | With explore_pct 100 and an unseen tile the move score is 5 = (4*100/100)*1 + 1.
FINDING | CHECK | With explore_pct 100 and a seen tile the move score is 1 = (4*100/100)*0 + 1.
FINDING | CHECK | With explore_pct 70 and an unseen tile the move score is 3 = (280/100)*1 + 1.
FINDING | CHECK | With explore_pct 150 and an unseen tile the move score is 7 = (600/100)*1 + 1.
FINDING | CHECK | A settler with no city on a seen tile scores 2 = 0 + 1 + 1 for the extra aiw_walk.
FINDING | CHECK | A found candidate (100) beats a build candidate (20) and any move candidate (at most 7) when no enemy is adjacent.
FINDING | CHECK | A win chance of 850 is excluded on easy (850 < 900) but is a candidate scoring 850 on normal (850 >= 600).
FINDING | CHECK | A capture candidate (900) beats an attack candidate of 850, so the empty city is taken.
FINDING | CHECK | On a tie the first candidate in scan order is kept because the comparison is strict greater-than.
FINDING | CHECK | With ten always-legal positive candidates the civ acts exactly agent_actions times: 3 easy, 6 normal, 8 hard.
FINDING | CHECK | On hard a rival city gets 1 extra shield a turn and a hard rival starts with 1 extra settler versus normal.
FINDING | CHECK | An enemy two tiles away with sight 1 produces no attack candidate, because it is not adjacent and therefore not visible.
FINDING | PANEL | The AI panel shows difficulty, personality, the goal FSM state, the ranked candidates with base and effective scores, the chosen verb and the AGENT row preview, all as a projection.
FINDING | RISK | The scientist and trader personalities have little to do while rivals research nothing and no trade verb is enumerated, so their tables are aspirational.
FINDING | RISK | The harness judges a fresh scratch game, not the live state, so a judge for "is this good now" is still missing.
FINDING | RISK | Promotion of a high-weight plan is still manual, so weights today only rank find results.
FINDING | RISK | Free-text model output is expensive and unjudgeable, so any model text must be fixed shape and script-judged.
FINDING | RISK | A per-difficulty memory horizon must stay symmetric with the human's fog or it silently becomes map hacking.
