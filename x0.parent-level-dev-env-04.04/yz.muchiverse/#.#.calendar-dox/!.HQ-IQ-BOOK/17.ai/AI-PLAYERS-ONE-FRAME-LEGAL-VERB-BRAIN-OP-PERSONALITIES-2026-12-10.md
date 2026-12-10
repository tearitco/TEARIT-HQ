# AI players for every game: one flexible frame. How close are we? (2026-12-10)

Labels: **RAN** = run with the result seen. **READ** = read in code or a doc today. **OPEN** = not built. **ASSUMED** = my judgement.
House `H` = `x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00`. BOOK = `.../#.#.calendar-dox/!.HQ-IQ-BOOK`.

## 1. Short answer
**We are close on the plumbing and far on the brain.** Every game already has the three things an AI player needs: a ledger of rows, a verb per action, and legality checks inside the rules op. Three games already have a small computer player, but each one is a private, hard-coded stopgap. What does NOT exist is the shared piece: one place where "which legal move should this player pick, and why" lives as data. The 2026-11-08 audit said exactly this about the AI layer: "a stack of good designs with zero callers". Today that is still true for the generic frame; the first callers are about to be BOTS and AOW.
My estimate (ASSUMED, not measured): a first working frame with two clients is about two to three focused days of work with the free workers; retrofitting Teropoly and the Civ line is another few days each.

## 2. What exists today (READ, with the exact place)
| Where | What its computer player is | Weakness |
|---|---|---|
| Teropoly `H/@.apps/deskopoly/ops/deskopoly.c` lines 867 to 976 | "STOPGAP pet policy": buy when affordable else skip; in debt pay, sell, mortgage or go bankrupt; accept an offer by a formula (tile price, tripled for a full colour group); bid by style multiplier (bold 130 percent, cautious 85, coin 100) | each line says "removal condition: M10 replaces it with personalities.pdl + BRAIN rows"; M10 is only PARTLY done; the policy is C code inside the rules engine, which breaks decision D92 (every rule an op, no native rules) |
| Civ line `H/@.apps/tearit-map/ops/tearit_civ_op.c` (case `tearit_civ`) | a `basic` agent seat (`SEAT | civ2 | agent:basic`) and a `legal <ledger>` verb that lists the legal moves | the `legal` verb is the RIGHT idea (it is the frame's key interface); the agent itself is one fixed behaviour |
| old `H/202.snes-civ` | a "greedy AI" in 1,949 lines of native C | no ledger, not reusable |
| WU sim `H/&.widgits/concept-bank/data/games/wu/personalities` | personalities as DATA | the only place the house already stores personalities as data; reuse its shape |
| Harness line (BOOK `17.ai/HARNESS-AS-GAME-BRAIN.md`) | a scratch playthrough, a result ledger, per-step weights (`playthrough_op`, `harness_bank_op`) are BUILT | the actor side (pet FSM or GOAP) is marked DESIGN, "no caller exists today" |
| `mech_step_op`, `tool_log_op`, `tool_ab_op`, `tool_score_op` (`H/&.widgits/_shared-lib/ops/`) | generic rule op, tool-use log, A/B and score | built; they are the scoring half a brain would feed |
| `ai_fsm_transition`, `ai_goap_plan`, `behavior_bank`, `task_router` | named in `17.ai/00-INDEX.md` | **do not exist** (audit 2026-11-08: zero files) |

## 3. The frame I propose (one shape for BOTS, AOW, Teropoly, Civ)
Design-choice test (house rule): one authority per fact, modular, scalable to the 10th game, long term, house shapes (op + data + a case that can fail).
1. **Each game op gets two read-only verbs** (the Civ `legal` verb generalised):
   `legal <dir>` prints one line per legal action: `ACT | <verb args> | <feature>=<number> | ...` and `features <dir>` is NOT needed if each line carries its own numbers (damage dealt, credits gained, distance to the enemy Queen, units lost, and so on). The game itself computes the numbers, because only the rules op knows them.
2. **ONE shared op `brain_op`** (OPEN, to build): `brain_op pick <personality.pdl> <legal-lines-file> <seed>` scores every line as the sum of `WEIGHT | feature | w` rows of the personality, adds a seeded tie-break, prints the chosen action line. It knows NO game rule, so a new game costs zero brain code.
3. **Personalities are data** (`personalities.pdl` per game): `PERSONALITY | bold`, `WEIGHT | damage | 3`, `WEIGHT | losses | -1`, plus optional `FSM | state | condition | next_state` rows for modes ("when my bank < 20 switch to cautious") and `BRAIN | rule | ...` rows for hand-written preferences. Weights are numbers a person or the harness changes; they are never set by a language model.
4. **A seat is a ledger row** (`SEAT | p2 | agent:bold`), as Teropoly and Civ already do ("a driver change is a row").
5. **The driver loop** is one tiny shared op: while the current seat is an agent: `legal` then `brain_op pick` then `do <chosen>`; stop at `end_turn` or game over. This is the generic version of `deskopoly_driver`.
6. **Judges that can fail** (a brain needs numbers, not opinions): (a) it NEVER picks an illegal action over N seeded games; (b) same seed, same game bytes; (c) it beats a seeded random player in at least X of Y games (the loss function the harness line already wants); (d) a sabotaged weight (damage weight set negative) loses more, proving the weights matter.
7. **Learning later, on the same shape:** the harness already records verified rows; tuning weights from won games (a bandit or a small search) changes only `WEIGHT` rows. A language model such as tomom may DESCRIBE a position in one fixed line; it never sets a number (house rule, attrition model). That keeps the AI free, local and gradable.
8. **FSM and the "autochess" feel:** a unit-level FSM (idle, advance, shoot, retreat) is the same table with `condition` features; the games you named (autochess, tactics) need exactly "evaluate legal actions with weights", so this frame serves them too.

## 4. How close, step by step
| # | Step | State | Needed |
|---|---|---|---|
| 0 | Games with a ledger, verbs, and legality in an op | RAN: Teropoly, Civ line, BOTS (`bots_op`, case `bots` 54 pass, 2026-12-10) | none |
| 1 | `legal` verb on each game | Civ has it; BOTS and AOW will get it in this build; Teropoly OPEN | one small verb per game |
| 2 | `brain_op` + a personality file format | OPEN | one op, a case with judges (a) to (d) |
| 3 | Two clients: BOTS and AOW with 3 personalities each (bold, cautious, economic) | OPEN | personality rows, a tournament case |
| 4 | Shared driver loop op, seats as ledger rows | OPEN (Teropoly's driver is the template) | one op |
| 5 | Retrofit Teropoly: replace the C stopgap by `legal` + personalities | OPEN | keep the pinned pets-only game replay identical |
| 6 | Retrofit Civ (`tearit_civ_op` agent) | OPEN | |
| 7 | Tune weights from harness-verified games | OPEN | after 3 |
| 8 | Unit FSMs for tactics, autochess-like boards | OPEN | after 4 |

## 5. What I am doing now
BOTS already exists as a rules op. In the AOW build I add `legal` to both games, then build `brain_op` with its judges and give both games three personalities, and a tournament harness case (bold vs cautious vs economic, seeded). That also yields material for a tutorial video: a seeded AI match is a replayable, photographable game.
## 6. Honest risks
- Weights alone play shallow games; the frame leaves room for search (a few plies of lookahead using the rules op itself as the simulator, which the ledger makes cheap: copy the ledger, try an action, score).
- AOW combat is coin flips: a brain needs the same seeded rolls the game uses, or it will cheat by peeking; the `legal` lines must give expected values, not outcomes.
- The Teropoly retrofit must not change the pinned replays; it needs its own parity case.

## 7. UPDATE 2026-12-10 (later the same day): steps 1 to 4 are partly built (commit 5b6daa07a)
- `brain_op` EXISTS (`H/&.widgits/_shared-lib/ops/brain_op.c`, case `brain` 19 pass): `pick` and `play`, personalities as WEIGHT rows, seeded tie-break, a sign-flip sabotage control.
- `bots_op legal` EXISTS (case `bots` 65 pass). Teropoly, Civ and AOW still OPEN.
- MEASURED (10 seeded BOTS games per pairing, none undecided): killer vs cautious 9 to 1 from seat 1 and 8 to 2 from seat 2; bold vs cautious 9 to 1; bold vs killer 9 to 1 (killer has no weight on advancing). So the weights matter and seat order matters little.
- Still OPEN: FSM mode rows, seats as ledger rows, the shared driver for a live window, lookahead search, weight tuning, the Teropoly and Civ retrofits.
