# 🧠 One brain, many games: how the secrets, Chimochio, DSR, huum and hai-cli can share modules and AI (2026-12-27)

Labels: **RAN** = I ran it today. **READ** = I read the file or header today. **DOC** = my reasoning, not tested. A module list built from file names is not proof two modules do the same job.

## 0. Short answers

1. **Did I see the secrets?** Yes. The folder `TSOTS SECRETS]0003` holds 34 files, byte-for-byte the same in both Desktop copies (RAN: `ls`, both copies, 34 each). I first read it on 2026-11-05 (my summary doc says so). Today I re-opened the AI parts (`Tsots Classical Peices.js` lines 168 to 262 and the "dumb over power" notes in `TsotsNotesGlobal`). I did **not** re-read the other 30 files today.
2. **The biggest finding: the shared AI chooser already exists.** `brain_op` (`&.widgits/_shared-lib/ops/brain_op.c`, 598 lines, first commit 2026-12-10) is "the ONE shared AI chooser for every game of the house". It knows no game rule. A game gives it legal actions with `feature=value` pairs; a personality is a set of `WEIGHT | personality | feature | integer` rows; it scores, breaks ties by a seeded hash, and prints one action. Its harness case `brain` is **19 PASS, 0 FAIL, 6 negative controls** (RAN).
3. **My Dec 25 plan duplicated it.** The vision doc proposed an `entity_pick_op` and a new "pack contract". `rival_pick_op` (which I wrote) is a smaller copy of the same idea. I did not search for it first, which breaks the house rule "verify absence". The fix is to build the pack contract **on top of `brain_op`**, not beside it (section 3).
4. **Only Chimochio uses `brain_op` today** (READ: callers are `chim_ai3_op`, `chim_auto_op`, `chim_learn_op`, the `bots` game case and its own harness). DSR, huum and hai-cli do not call it.
5. **So the pink-ghost test already has its host.** A Chimochio personality (`aggressive`, `greedy`, `cautious`, `loyal`; 86 WEIGHT rows in `@.apps/chimochio/personalities.pdl`) is a pink ghost. The open question is not the engine, it is the **feature vocabulary** (section 4).

---

## 1. What the secrets actually say about the AI (READ)

From the owner's 2015-2019 notes (`Tsots Classical Peices.js`, `TsotsNotesGlobal`):

| Secret | What it says | Where it landed |
|---|---|---|
| **Soul Brain** | the dungeon master and score keeper; manages games on all boards, including AI; takes round-robin turns, an AI seat just "takes 2 AI moves" | `chim_fsm_op` (1,047 lines: phase and action budget; derives, appends nothing) |
| **AI strategy brain** | "decides on strategy based on field evaluation", `boardScan()` | `chim_attention_op` (767 lines: integer attention over the board, six weighted terms, no neural net) |
| **AI move brain / attack brain / state check brain** | move range limit, attack functions, the check of state | `chim_ai3_op` (2,807 lines: derives the legal ACT lines and their features) and `brain_op` (chooses) |
| **Difficulty = simple numbers** | "controls the power of the AI through simple numbers" | personalities and RULE rows |
| **Dumb over power** | classic AI does not out-think you; it gets stronger stats by rating, and the rating is shown to the player | not built as a rating; stats and personalities exist |
| **Pieces learn skills on a curve** | a new skill sucks and backfires, then improves | `chim_learn_op` (842 lines: header says offline policy improvement from finished match ledgers, derive only, one output file) and the skill ops |
| **Manager puts an AI brain event on the map** | the AI is an event, not a hidden loop | `chim_auto_op` drives it; the house rule (every rule is an op called by an event page) matches |

**One note changes the plan.** The owner wrote the attrition idea in 2015-2019 form: make AI hard with numbers, not with science, and say so to the player. That is exactly "rules first, small weights, harness as the loss".

---

## 2. The module map: what is shared, what is copied, what is missing

Built from file names and headers (READ). "Copy" means a similar job exists in two places; I have **not** diffed them.

| Module | Chimochio | DSR | huum | hai-cli | Verdict |
|---|---|---|---|---|---|
| **Chooser** (score legal actions) | `brain_op` via `chim_ai3_op` | none | none | router and concept bank (keyword weights) | one real chooser, one look-alike. **Unify** |
| **Legal-action list** | `chim_ai3_op` derives it | `dsr_sweep_op` enumerates every action in every state (THEIR CLAIM, I did not read its code) | people tick moves anyone | none | each game needs its own; DSR's sweep may already be the list |
| **Needs and life** | `chim_life_op` (981), `chim_pet_op` (568) | none | `huum_life_op` (a clock that ticks people and chat) | none | **possible copy**; needs a diff before anyone merges |
| **Clock** | `chim_clock_op` | `dsr_clock.h` | `huum_life_op` clock | `lc_clock` (house) | **four clocks**; a clock-as-op standard is missing |
| **Market and prices** | `chim_market_op` (stock price, shipments, gasoline) | `dsr_core.h` (prices, quarters, credit) | none | none | plus title-game `trade_op`: **three economies, no shared price** |
| **Bank, loans, tax** | `chim_bank_op` (923: banker, loans, 15,000 tax, interest) | tax, credit line, bankruptcy, margin | none | none | **both came from the same idea**; DSR is the better tested |
| **Law and crime** | `chim_law_op` | antitrust suit | none | none | no sharing; different rules |
| **Memory** | `chim_memory_op` (a projection of rows) | none | none | concept bank | one projection idea, two stores |
| **Learning** | `chim_learn_op` (offline, from ledgers) | none | none | tutorial Laplace weights | **the missing S3 may be half built here**. Read it |
| **Chat and voice** | `chim_chat_op` and Kokoro | none | `huum_chat_op` and `voice_say` (Kokoro) | the reply router | **two chat brokers** over one voice path |
| **Ledger** | append-only ledger, all ops derive | ledger replay (`dsr_core.h`) | `people.pdl`, `talk.pdl` with caps | state files | same house rule, same shape |
| **Rating / ladder** | `chim_ladder_op` | none | none | none | one user |

**What this says:** the *shape* is already shared (ledger, derive-only ops, no ghost data). The *work* is duplicated in four places: clock, chat broker, economy and needs.

---

## 3. Fix the plan: the entity pack sits on `brain_op`

The pack contract I wrote (Dec 25) had: observation, legal verbs, seed in; one verb out. `brain_op` already has that. The mapping:

| Pack idea (vision doc) | Already in `brain_op` |
|---|---|
| host hands over observation and legal verbs and a seed | `legal.txt` with `ACT <text> ; feature=value ; ...` and a seed argument |
| the pack returns ONE verb | prints only the action text |
| style weights | `WEIGHT | personality | feature | integer` rows |
| seeded tie-break | splitmix64 of (seed, line index), lowest hash wins |
| packs are data, never creator code | rows only; bounds: 64 rows, 256 ACT lines, 16 argv words |
| a negative control | compile-time `BRAIN_MUT_SIGN` flips every weight (RAN via case) |

So **S1 is mostly done.** What my `rival_pick_op` adds is only a verb:style pair syntax. It should become a thin adapter that writes a `legal.txt` and calls `brain_op`, or be retired. I'd rather retire it than keep two choosers (the 30 hand values stay as a test).

**What is genuinely missing:**
1. A **per-game feature adapter** (each game says what `cap_value`, `threat`, `dist_improve` mean for its actions).
2. A **shared feature vocabulary**, or a mapping table, so a personality moves between games (section 4).
3. **Learning from verdicts** in a form every game can call (`chim_learn_op` may be the model).
4. **Rating** (Elo exists in the notes and in `chim_ladder_op`).
5. A **cost record** (tokens are `na` in the JOBROW ledger).

---

## 4. The pink-ghost test, made precise

A personality is a map from **feature names** to weights. Chimochio's features are things like `cap_value`, `banker_cap`, `king_cap`, `dmg`, `dist_improve`, `threat`. A DSR action would have features like `price_change`, `cash_ratio`, `debt_ratio`, `tax_due`. `aggressive` weights `cap_value` 3; DSR has no `cap_value`, so the same row does **nothing** there (brain_op counts a missing weight as 0).

Two honest ways out:
- **A. Shared small vocabulary** (DOC): `gain`, `risk`, `cost`, `progress`, `safety`. Each game's adapter maps its own numbers to these. A personality is then portable and a pink ghost means the same thing in two games.
- **B. Per-game weight sets under one name** (DOC): the entity carries `aggressive@chimochio` and `aggressive@dsr`. Simple, less magic, weaker product story.

My recommendation (DOC, the design-choice test: one authority, modular, scalable): **A for five shared features, B for everything else.** The falsifiable test stays the one I wrote: one personality row, two games, different play, and the same personality returns the same picks on the old game.

**Revised second host:** Chimochio, because it already feeds `brain_op`. The snake plan (Dec 25) is retired. A cheaper second game is the **DSR trading desk as a work-mode host**: legal actions are buy, sell, short, cover, pass; the verdict is net worth after N quarters (a number the ledger already computes). That is also the first honest "work" test of an entity.

---

## 5. How each product shares in and out (DOC)

```
secrets (rules, numbers)  ->  Chimochio ops (derive legal + features)
                                   |
                              brain_op  <- personality rows (the pink ghost)
                                   |
        +--------------------------+--------------------------+
     Chimochio                    DSR                       huum
   (PvP army, play)         (trading, work)          (people, chat, life)
        |                          |                         |
        +---- ledgers: the verdict rows that grade the personality ----+
                                   |
                         chim_learn_op style: weights from verdicts
                                   |
                  hai-cli router: the same chooser for "which tool"
```

- **DSR gives** a price and company table (a projection from its ledger) and a hard verdict (bankruptcy, net worth). **Takes** personalities for its AI players (the original game had computer players; their rule is "control takes more than any computer player", a fixed weight today).
- **huum gives** people, a clock tick and a chat broker. **Takes** `brain_op` for who each person walks to and talks to (features: distance, need, last words). A candidate for the first free-worker module.
- **hai-cli gives** a launcher and a keyword router. **Takes** the same `brain_op` contract so "which tool" is a `legal.txt` of tool actions scored by concept weights (attrition tier 0: rules before a model).
- **Chimochio gives** the best derived-feature set we have, and the first ladder.

---

## 6. Free workers: bounded jobs with a judge (DOC plan, nothing run)

| # | Job | Judge | Size |
|---|---|---|---|
| 1 | Read `chim_learn_op` and `chim_ai3_op` and write a one-page "what is the pack contract" with file:line | I read every line | S (mine) |
| 2 | `rival_pick_op` becomes an adapter over `brain_op` (keep 30 hand values) | case `rival_pick` plus `brain` | S |
| 3 | DSR legal-list op: print every legal action with features for the current state | a hand-computed fixture plus `dsr_sweep_op` count | M |
| 4 | Trading personalities for DSR (3 rows each) and a harness case that runs 20 quarters and compares net worth | a measured difference, negative control | M |
| 5 | huum people choose a partner with `brain_op` | case `huum_life` unchanged plus a new one | M |
| 6 | Convert the three Chimochio `.sh` runners to harness cases | the same assertions pass | S |
| 7 | Clock-as-op: one shared tick op, four callers (diff first, decide second) | the four existing cases | M to L |
| 8 | One chat broker for huum and Chimochio | both cases | M |

Keep for me: reading every line, the hand values, the feature vocabulary decision, and the merges.

---

## 7. Corrections to my own earlier docs
- Vision doc (Dec 25) section 2: the "entity pack contract v0" is **`brain_op` plus a feature adapter**. Fix when the contract note (job 1) is done.
- Vision doc section 4, S1: marked "design". It is mostly built. S3 (learning) may be half built in `chim_learn_op`; unproven until read.
- Vision doc section 11: the snake host is replaced by Chimochio and a DSR trading host.
- ML-team briefing: add `brain_op` to the list of existing pieces.
- Bird's-eye doc (Dec 27): item 6 and the "second host" paragraph said Chimochio "may" fit; I now have the `brain_op` evidence.

## 8. Not done, not known
- I did not read the bodies of `chim_learn_op`, `chim_fsm_op` or `chim_ai3_op`, only headers.
- I did not run any Chimochio test (they sit outside the harness).
- No DSR code was read; "legal list" in the DSR column is a guess from the sweep op's description.
- No window or photo this session. The live binaries are not rebuilt.
- The twelve-item secrets backlog (opencode) is unchanged; story mode is still not built.

## 9. References
`&.widgits/_shared-lib/ops/brain_op.c`; case `&.widgits/_shared-lib/harness/cases/brain.pdl`; `@.apps/chimochio/personalities.pdl`; `@.apps/chimochio/ops/chim_{fsm,attention,ai3,auto,learn,memory,life,pet,bank,law,market,chat,ladder}_op.c`; `@.apps/huum/ops/huum_life_op.c`; `&.hq-apps/dsr/ops/`; `&.hq-apps/hai-cli/`; `16.game/TSOTS-SECRETS-VISION-SUMMARY-2026-11-05.md`; `16.game/SECRETS-BACKLOG-V2-2026-12-16.md`; `17.ai/AI-ENTITIES-DROP-IN-PRODUCT-VISION-AND-ROADMAP-2026-12-25.md`; `08-roadmap/BIRDS-EYE-FINDINGS-LORE-CITIES-CHIMOCHIO-ATTRITION-AND-DSR-BACKBONE-2026-12-27.md`. Source notes: Desktop `🤖️🪤️🏠️/xv.👨🏽‍🚀️RMMV+sec]linux…/TSOTS SECRETS]0003` (read-only).
