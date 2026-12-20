# Civ rules DRAFT: research (free worker, 2026-12-20)

Worker draft (opencode, judged by cite_judge: quotes verbatim from the given civ-snes files). NOT read in full by me, numbers marked GUESS are guesses, nothing here is built. Source job: @.apps/0_the_title_screen/jobs/civrules_research.job.pdl.

# Research and technology choice - DESIGN draft

DESIGN (not built), 2026-12-20. The research verb, the tech tree, the cost, the progress per turn, and what each advance unlocks, written as OPS with RULE rows (house rule D92: every rule is an op, its numbers in RULE rows, a harness case beside each, nothing hard-coded).

Sources, only these: civ_rules.pdl, civ_tech.pdl, civ_verbs.pdl, civ_state.pdl, civ_text_head.pdl, sidebar_plan.md.

Labels: FACT = already in the files; GUESS = my number or shape, with a removal condition; DESIGN = proposed, not built.

In one paragraph: a civ CHOOSES one advance (`research`, one RESEARCH row); each turn it EARNS science points from the science share of its cities' trade; at an endturn, when the bank reaches the advance's cost, it LEARNS it (one LEARN row); the cost is `tech_cost_base x (known + tech_cost_known_add)`; everything else (known set, bank, cost, available list, ETA, unlocks) is REPLAYED from the ledger and never stored. The right panel lists known advances, the target's progress and one Research button per available advance.

## 1. What the files give today

- `research civ advance` already exists as a verb: refused 4 for an unknown advance, an already known one, or a missing prerequisite (the first missing one named), one RESEARCH row, learned at an endturn.
- The cost is already a rule: tech_cost_base (30) x (advances known + 1); leftover points carry; rivals research nothing (STOPGAP).
- The tree is data: 68 TECH rows with two prerequisites each ('-' = none) and 6 UNLOCK rows, in civ_tech.pdl.
- The refusal words already exist: "No such advance", "Already known", "Needs {U}".
- The science share comes from the trade split: rate_sum 10, defaults 0 luxury / 5 tax / 5 science, rate_max 6 under Despotism.
- The right panel is planned: "Tech: known techs, what is being researched, what each unlocks".
- Nothing is built: DESIGN.

EVIDENCE | civ_verbs.pdl | one ledger row RESEARCH; the advance is learned at an endturn when the science points reach its cost
EVIDENCE | civ_rules.pdl | The cost of an advance: tech_cost_base x (advances known + 1) science points
EVIDENCE | civ_tech.pdl | 54 advances with two prerequisites, transcribed in full
EVIDENCE | civ_text_head.pdl | No such advance

## 2. (a) The verbs

The op family is the one civ op. Four verbs touch research; two write, one reads, one is the clock.

```
civ_op <ledger> research <civ> <advance>       # write: RESEARCH
civ_op <ledger> tech <civ>                     # read: no row (the panel's data)
civ_op <ledger> rates <civ> <lux> <tax> <sci>  # write: RATES (already exists; sets progress per turn)
civ_op <ledger> endturn                       # write: TURN, then 0..1 LEARN per civ (the clock)
```

### research - page yes, trigger ui, args `civ advance`

What it does: sets the civ's research target for the coming endturns. One target (tech_queue_max, GUESS 1); a later call replaces it (the last RESEARCH row wins, the pattern the SEAT row already uses). Switching keeps the science bank (tech_switch_keeps_bank, GUESS 1). The target is what `endturn` tries to learn; it changes nothing else.

Refusals, exit code 4, one text each:

| when | text (exists) |
| --- | --- |
| the id is not a TECH row | "No such advance" |
| the advance is already known | "Already known" |
| a prerequisite is unknown (mode 1 = every listed one) | "Needs {U}", U = the first missing prerequisite in the TECH row's column order |

A refused call appends nothing; only the result projection says `refused: <why>`. An unknown civ id is also exit 4, but no text exists for it (RISK).

### tech - read op, args `civ`

What it does: prints the derived tech state for the panel and for scripts: known list, target, science bank, next cost, science per turn, ETA, available list, and the unlocks of every advance. It appends NO ledger row and stores nothing. Unknown civ: exit 4 (text GAP).

### rates - page yes, trigger ui, args `civ lux tax sci` (exists)

What it does: the trade split in tenths; the science share is progress per turn. Refusals, exit 4: "Rates must add up to 10" (sum <> rate_sum) and "No rate may be above 6" (any rate > the government's maximum: rate_max 6 under Despotism, rate_max_monarchy 7, rate_max_republic 8). One RATES row.

### endturn - page yes, trigger ui, args none (exists)

What it does for research, after production and births: adds this turn's science points to each civ's bank; then, for each civ that has a target and a bank >= its cost, appends one LEARN row, subtracts the cost, clears the target (tech_target_clears, GUESS 1) and recomputes the cost. The rival agent plays after, and it never researches (STOPGAP in civ_rules.pdl). No refusal.

## 3. (b) The ledger rows

One line each, pipe separated, like the existing rows. The files name RESEARCH, RATES and TURN; the field lists below are GUESS (the row grammar is not in the given files) and LEARN is a GUESS row name, because no row name for "learned" exists yet.

```
RESEARCH | <civ> | <advance> | <turn>          # the choice; last row per civ wins
RATES | <civ> | <lux> | <tax> | <sci> | <turn>  # exists; the split in tenths
TURN | <n+1>                                   # exists; the clock
LEARN | <civ> | <advance> | <turn>              # the fact: this advance is now known
```

Rules of the rows:

- RESEARCH is a CHOICE, not a fact: an advance is known only after a LEARN row. Switching or repeating RESEARCH never marks anything known.
- LEARN stores no cost and no bank: both are recomputed from the known count and the earlier turns, so storing them would be ghost data that can disagree.
- A refused verb appends nothing.
- The civ field is the civ number (GUESS; civ_count 8).
- The ledger is append-only and the authority: never delete, never hand-edit; verify refuses with 14.

EVIDENCE | civ_verbs.pdl | who plays a civ: human or agent:basic (a row; the last row wins)
EVIDENCE | civ_state.pdl | the ledger is the authority; never delete, never hand-edit: verify refuses with 14
EVIDENCE | civ_rules.pdl | Leftover points carry to the next advance; rivals research nothing

## 4. (c) RULE rows

The rows as they would read in civ_rules.pdl. Every NEW value is a GUESS; the existing ones are restated so the block is complete.

```
# ---- research: rows that already exist
RULE | tech_cost_base | 30
RULE | rate_sum | 10
RULE | rate_default_lux | 0
RULE | rate_default_tax | 5
RULE | rate_default_sci | 5
RULE | rate_max | 6
RULE | cost_phalanx | 20
RULE | cost_legion | 20
RULE | score_future | 5
# ---- research: new rows, every value a GUESS
RULE | tech_cost_known_add | 1
RULE | tech_start_known | 0
RULE | tech_bank_start | 0
RULE | tech_queue_max | 1
RULE | tech_prereq_mode | 1
RULE | tech_target_required | 1
RULE | tech_switch_keeps_bank | 1
RULE | tech_target_clears | 1
RULE | sci_remainder_carry | 0
RULE | unlock_gates_build | 1
RULE | tech_ui_rows | 10
```

| RULE | value | label | read by | harness case |
| --- | --- | --- | --- | --- |
| tech_cost_base | 30 | FACT | research, endturn, tech | H1, H3 |
| rate_sum | 10 | FACT | rates, endturn | H4 |
| rate_default_lux | 0 | FACT | rates | H4 |
| rate_default_tax | 5 | FACT | rates | H4 |
| rate_default_sci | 5 | FACT | endturn | H4 |
| rate_max | 6 | FACT | rates | H17 |
| cost_phalanx | 20 | FACT | build, tech panel | H19 |
| cost_legion | 20 | FACT | build, tech panel | H19 |
| score_future | 5 | FACT | score op (not in the given files) | none yet (RISK) |
| tech_cost_known_add | 1 | GUESS | research, endturn | H1, H2 |
| tech_start_known | 0 | GUESS | start | H12 |
| tech_bank_start | 0 | GUESS | start | H6 |
| tech_queue_max | 1 | GUESS | research | H10 |
| tech_prereq_mode | 1 | GUESS | research, tech | H13 |
| tech_target_required | 1 | GUESS | endturn | H9 |
| tech_switch_keeps_bank | 1 | GUESS | research | H11 |
| tech_target_clears | 1 | GUESS | endturn, tech | H8 |
| sci_remainder_carry | 0 | GUESS | endturn | H5 |
| unlock_gates_build | 1 | GUESS | build, tech | H19 (partial: no build rows yet) |
| tech_ui_rows | 10 | GUESS | tech panel | H21 |

Removal conditions: tech_cost_known_add goes when the Civilopedia cost chart is read; tech_start_known needs a start-advance list (GAP today: if it were > 0 the data does not say which advances); the boolean rows go when the real game's rule is read from a source; tech_ui_rows goes when the panel has a real page height.

## 5. The math: cost and progress per turn

Integer only (D93). For civ c at turn t:

- trade T(c,t) = the sum of its cities' trade, from the stage B yields of the worked tiles (centre plus `size` tiles), after the Despotism cap (a square giving despot_cap 3 or more of one thing loses one).
- science rate s(c,t) = the last RATES row's sci for c at or before t, else rate_default_sci 5.
- science this turn S = floor(T x s / rate_sum); the remainder is dropped (sci_remainder_carry 0, GUESS).
- known n = tech_start_known + the LEARN rows of c.
- cost K = tech_cost_base x (n + tech_cost_known_add) = 30 x (n + 1).
- bank B = tech_bank_start + the S of every turn so far - the K paid at each LEARN.
- ETA = ceil((K - B) / S) turns, or "never" when S = 0. The ETA is display only (a projection, no outcome reads it); the rounding is part of the projection, not a rule.

Worked example, all numbers from the files: a size-1 city on grass with its only tile in radius water. Trade = grass centre 0 + water 2 = 2 (below the cap 3). At the default science rate 5: S = floor(2 x 5 / 10) = 1 a turn. With n = 0, K = 30: the bank is 30 at the end of turn 30, so the first advance is learned on endturn 30. At science rate 4: S = floor(8 / 10) = 0, so it is never learned.

The tree: a TECH row is available when it is unknown and every prerequisite that is not '-' is known (mode 1). One path through the tree, each step one of the two prerequisites: alphabet -> mathematics -> astronomy -> theory_of_gravity -> atomic_theory -> nuclear_fission -> nuclear_power -> fusion_power.

## 6. (d) Derived, never stored

Replayed from the ledger every time; no field, no file, no row holds them:

- the known set (tech_start_known plus the LEARN rows);
- the effective target (the last RESEARCH row per civ, dropped when it is known: tech_target_clears);
- the science rate (the last RATES row) and the science per turn;
- the total trade (the stage B yields, the worked tiles, the Despotism cap);
- the science bank and the leftover after each LEARN;
- the cost of the next advance and the ETA;
- the available set (unknown + prerequisites met) and the locked set with each missing prerequisite;
- the unlock list of every advance (the UNLOCK rows, the two government advances, the space parts);
- the panel itself: every line and every button.

Stored, and only this: the RESEARCH choice, the RATES choice, the LEARN facts, the TURN counter.

EVIDENCE | civ_state.pdl | a PROJECTION of the fold, safe to delete
EVIDENCE | sidebar_plan.md | Each panel is a data page of buttons plus read-only lines, each button one verb, each line derived from the ledger.
EVIDENCE | civ_rules.pdl | Integer only (D93).

## 7. (e) Harness checks

Each has a hand-computed expected value. A harness copies the rules, so the numbers below are the shipped ones.

| id | pins | scenario | expected (hand computation) |
| --- | --- | --- | --- |
| H1 | tech_cost_base, tech_cost_known_add | 0 advances known | cost = 30 x (0 + 1) = 30 |
| H2 | tech_cost_known_add | 5 known | cost = 30 x (5 + 1) = 180 |
| H3 | tech_cost_base | the last advance (67 known); all 68 | last = 30 x 68 = 2040; total = 30 x (68 x 69 / 2) = 30 x 2346 = 70380 |
| H4 | rate_sum, rate_default_sci, yields | size-1 city on grass, only tile water, default rates | trade = 0 + 2 = 2; S = floor(2 x 5 / 10) = 1 a turn |
| H5 | sci_remainder_carry | same city, sci rate 4 | S = floor(8 / 10) = 0 (with carry it would eventually be 1) |
| H6 | tech_bank_start | S 1, bank 0, cost 30, target set | bank 29 after turn 29; LEARN on endturn 30, bank 0, cost 60 |
| H7 | the leftover | S 4, bank 0, cost 30 | LEARN on endturn 8 with bank 32, leftover 2; next cost 60, 58 to go -> ceil(58 / 4) = 15 turns |
| H8 | tech_target_clears | bank 100, cost 30, target set | one LEARN, bank 70, target empty (no second LEARN that turn) |
| H9 | tech_target_required | bank 100, no target | no LEARN row, bank stays 100 |
| H10 | tech_queue_max | research alphabet, then writing | two RESEARCH rows, effective target writing (last wins) |
| H11 | tech_switch_keeps_bank | bank 20, target alphabet, switch to writing | bank still 20, cost still 30 |
| H12 | tech_start_known, TECH rows | nothing known | available = 14 (the TECH rows with '-' and '-') |
| H13 | tech_prereq_mode | alphabet known | available = 13 (14 - 1; mathematics still needs masonry). Mode "any" would give 14 |
| H14 | the prerequisite order | research bridge_building, nothing known | exit 4, names construction (column 1), not iron_working |
| H15 | the known refusal | alphabet known, research alphabet | exit 4, "Already known" |
| H16 | the unknown refusal | research flying_car | exit 4, "No such advance" |
| H17 | rate_max, rate_sum | rates 0 7 3, then 3 3 3 | exit 4 "No rate may be above 6"; exit 4 "Rates must add up to 10" |
| H18 | the rules hash | edit tech_cost_base after start | verify exit 14 |
| H19 | cost_phalanx, unlock_gates_build | bronze_working known | panel lists phalanx, cost 20; build phalanx is still refused today (no build row) |
| H20 | cost_apollo, cost_structure | space_flight known | panel lists apollo 600 and structure 80 |
| H21 | tech_ui_rows | 13 available, 10 rows a page | pages = ceil(13 / 10) = 2 |

H3 is the whole tree's price; it is also the sanity bound for the panel's "all advances" figure. H4, H6 and H7 chain: 2 trade -> 1 science -> 30 turns for the first advance.

EVIDENCE | civ_tech.pdl | Their own prerequisite rows are NOT in my sources: STOPGAP no prerequisite
EVIDENCE | civ_verbs.pdl | what a city makes: settler or warrior (refused 4 when it already makes that)

## 8. (f) The right-sidebar panel and its buttons

The Tech panel (sidebar_plan.md item 2), all lines derived, no stored state:

```
+-- Tech: Romans ---------------------------------------+
| science 2 a turn                                     |
| Researching: writing   12/90   (39 turns)             |
| Known (2)                                            |
|   alphabet    unlocks: -                              |
|   masonry     unlocks: -                              |
| Available (13)                                       |
|   [Research]     bronze working   90  unlocks: phalanx |
|   [Research]     ceremonial burial 90 unlocks: -       |
|   [Researching]  writing          90  unlocks: -       |
|   ...                                                |
+------------------------------------------------------+
```

- Header: the civ and its science per turn (derived: trade x sci rate / 10).
- Progress line: target, bank / cost, ETA; when no target: "pick an advance". Cost 90 above = 30 x (2 known + 1), ETA 39 = ceil((90 - 12) / 2).
- Known: one read-only line per known advance, in civ_tech.pdl order, with its unlocks.
- Available: one line per available advance and ONE BUTTON PER AVAILABLE ADVANCE. The button is the only interactive element: it runs `research <civ> <advance>` and appends one RESEARCH row. The current target's button reads "Researching" (pressing another replaces it; there is no cancel button in the first cut, DESIGN).
- No locked list by default; the tech detail page may show each missing prerequisite (derived).
- What each advance unlocks, all derived from data: a unit (the 6 UNLOCK rows, with its cost row), a government (monarchy, the_republic), or a space part (space_flight, plastics, robotics). Most advances show "-": 61 of the 68 have no effect yet (RISK).
- Refresh: after every verb the panel is regenerated from `tech <civ>` and written only when its bytes change (the projection rule). Delete it and it comes back.
- The Status panel (item 1) carries the same research line plus the rates buttons (lux / tax / sci), each one `rates` call.
- New TEXT rows carry the labels (ids GUESS, DESIGN): Tech, Known, Available, Research, Researching, Pick an advance, N turns, unlocks: {U}. Text lives in data, not in the op.

EVIDENCE | sidebar_plan.md | Tech: known techs, what is being researched, what each unlocks
EVIDENCE | sidebar_plan.md | Status: turn, gold, tax/lux/sci rates
EVIDENCE | civ_text_head.pdl | the words of the "next" line of the side panel (CONFIG)
EVIDENCE | civ_text_head.pdl | STAGE C (D174): advances (at most 40 characters)

## 9. Risks and gaps

- phalanx and legion have costs, stats and unlocks but NO build rows (`build` takes settler or warrior only), so a researched unlock cannot be built yet.
- The 14 base advances have STOPGAP no prerequisite, so the root of the tree is not the real one.
- Rivals research nothing: only human civs advance.
- 61 of the 68 advances unlock nothing in the data (6 UNLOCK rows over 5 advances, plus 2 government advances).
- There are no advance display names in the data: "Needs {U}" and the panel can only show ids today.
- The UNLOCK row mixes real units with the space parts apollo, structure, component and module, so the op must treat them differently (a unit is buildable, a part is a project).
- The cost formula is a STOPGAP with no source; score_future has no future advance to score and no score op in the given files.
- The rules hash includes civ_tech.pdl, so editing the tree refuses an old ledger (exit 14) with no migration path.
- Progress is derived: a changed formula reinterprets every old ledger, and the hash guard only covers ledgers played under the same rules.
- No unknown-civ text, no "cannot build that" text (both are GAPs).

## 10. Evidence used

EVIDENCE | civ_tech.pdl | the advances of civ-snes (CONFIG, D174 stage C)
EVIDENCE | civ_tech.pdl | its bytes are folded into the rules hash of the NEW row
EVIDENCE | civ_verbs.pdl | The rules are ONE op (civ_op, decision D157): every verb below is a rule of it, the ledger is the only authority.
EVIDENCE | civ_verbs.pdl | refused 4 in plain words when it is unknown, already known, or a prerequisite is missing (the first missing one is named)
EVIDENCE | civ_verbs.pdl | Next turn: append TURN n+1, then production, births, fresh move points, then the rival agent plays (the only thing that advances time)
EVIDENCE | civ_verbs.pdl | the sum is 10, no rate above 6 under Despotism: STOPGAP
EVIDENCE | civ_rules.pdl | The hash of every RULE row is in the first ledger row: edit a number after a game began and the ledger is refused (exit 14).
EVIDENCE | civ_rules.pdl | monarchy (advance monarchy: no despotism penalty, martial law)
EVIDENCE | civ_rules.pdl | The Apollo Program wonder (Space Flight, 600 resources) must exist anywhere in the world before anyone builds spaceship parts
EVIDENCE | civ_state.pdl | the 68 advances and the units they unlock (its rows are part of the rules hash in the NEW row)
EVIDENCE | civ_text_head.pdl | Needs {U}
EVIDENCE | sidebar_plan.md | no panel ships without its verbs as ops with RULE rows and a harness case

## 11. Findings

FINDING | VERB | research is the only write verb of the system and it appends exactly one RESEARCH row, while the advance itself is learned inside endturn.
FINDING | VERB | research refuses with exit 4 for an unknown id, an already known advance or a missing prerequisite, and all three texts already exist in civ_text_head.pdl.
FINDING | VERB | tech is a read op that appends no row and feeds every line of the right panel.
FINDING | VERB | rates changes the science share and therefore progress per turn, and its two refusals (sum, maximum) are already defined.
FINDING | ROW | RESEARCH records a choice only, so the last RESEARCH row per civ wins and no advance is known until a LEARN row exists.
FINDING | ROW | LEARN (a GUESS name, since the files name only RESEARCH) records each advance actually learned at an endturn.
FINDING | ROW | LEARN carries no cost and no bank, because both are recomputed from the known count and the earlier turns.
FINDING | ROW | A refused verb appends nothing and only the result projection says refused with the reason.
FINDING | RULE | The +1 of the cost formula becomes tech_cost_known_add (GUESS 1), so no number is hard-coded in the op.
FINDING | RULE | Every new number is a GUESS with a harness case beside it, as D92 asks.
FINDING | RULE | tech_queue_max and tech_target_clears (both GUESS) are what limit a civ to one learned advance per endturn.
FINDING | DERIVED | The known set, the bank, the next cost, the available set, the ETA and the unlock lists are replayed from the ledger and never stored.
FINDING | DERIVED | Science per turn is itself derived from the stage B trade yields and the RATES split, so no progress counter exists anywhere.
FINDING | CHECK | At the start exactly 14 advances are available, the TECH rows whose two prerequisites are '-'.
FINDING | CHECK | With alphabet known 13 are available, which also pins tech_prereq_mode to every rather than any.
FINDING | CHECK | The first advance costs 30, the 68th costs 2040 and all 68 cost 70380 science in total.
FINDING | CHECK | A size-1 city working one water tile makes trade 2, so at the default science rate 5 it earns 1 science a turn and the first advance lands on endturn 30.
FINDING | CHECK | Editing a RULE after start makes verify refuse with exit 14, because the rules hash is in the first ledger row.
FINDING | PANEL | The Tech panel lists known advances, the target's progress and exactly one Research button per available advance, every line derived.
FINDING | PANEL | The panel is a projection regenerated by the read op and written only when its bytes change, so it stores nothing.
FINDING | RISK | phalanx and legion have costs and unlocks but no build rows, so a researched unlock cannot be built yet.
FINDING | RISK | The 14 base advances are STOPGAP with no prerequisite, so the root of the tree is not the real one.
FINDING | RISK | Rivals research nothing, so only human civs ever advance.
FINDING | RISK | Only 6 UNLOCK rows and 2 government advances give an effect, so 61 of the 68 advances unlock nothing yet.
FINDING | RISK | There are no advance display names in the data, so ref_needs {U} and the panel can only show ids.
FINDING | RISK | The UNLOCK row mixes real units with the space parts apollo, structure, component and module.
FINDING | RISK | The cost formula is a STOPGAP with no source, and score_future has no future advance to score and no score op in the given files.
