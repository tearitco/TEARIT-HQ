# 🧩 The 10-Minute Loop: my design choices, and the free-worker module map
*2026-12-25 · Claude (Sonnet 5.5) · the owner said: "you make these choices for now, document them, then figure out how to get the most out of free workers for modules, and fill out as many modules as we can with free workers before we start."* · 🏷️ DECISION = my call, the owner may change it · 🧪 RAN = run today · 📖 READ · 🎲 GUESS

---

## 1. ✅ Design choices (answers to the eight questions)

| # | Question | 🎯 DECISION | 💡 Why |
|---|---|---|---|
| 1 | How does the clone reach the frontier? | **By helicopter from the mission tablet.** NEW CLONE spawns at Mothra Base on Earth (the one allowed teleport); the helicopter ride is a short scripted hop (a move or a screen change, no flight model). Boat is later. | The helicopter is already "the mission menu" in the sprint doc and the 2026-12-21 design says travel is by a moving entity, not a page switch. |
| 2 | What do mushrooms do? | **Six mushrooms: 2 good** (two stats up, +1 to +3), **2 bad** (two stats down), **2 weird** (swap two stats). The stat change itself is the "thumb"; no thumbs verb. Numbers live in `mushrooms.pdl` and RULE rows. | NIGHT 31 says a harness verdict replaces the thumb. It is also the cheapest surprise: one data row per mushroom. |
| 3 | What does evolution look like? | **Same colour, bigger, with a lighter accent colour that appears.** Stages: Hatchling (level 1, scale 70), Youngling (3, 85), Grown (6, 100), Elder (10, 108). | The pet-trainer looks table already has exactly these stages and scales; the accent is one new field per species. |
| 4 | Trade rules? | **Terumon for terumon, terumon for tears, or a gift (price 0).** A **5 percent rake** on tears (matches the TEAR-IT auction). **Nobody may sell or give away their last terumon.** | Reuses a number the house already grades; the "last terumon" rule keeps a new player from ending a session empty-handed. |
| 5 | Centroid first version? | **Two FSM clones on this machine meeting in one ledger, no network.** The rule row `trade_allowed` gates trading. | The 2026-12-21 design already makes trade a RULE row; a network is a later step. |
| 6 | Named rival clones? | **Mags** (haggler), **Pico** (hoarder), **Dax** (gambler), **Wren** (explorer), **Odo** (collector). Invented names, no lore names. | Five styles cover the five things a player can want; the names are short and unrelated to unpublished IP. |
| 7 | Is 10 minutes a hard limit? | **No. It is the length of the first good recorded run**, and the target for a stranger's first sitting. | A hard limit would push us to cut fun; a recorded run is something we can score. |
| 8 | Which "wow" goes in the 20-second film? | **Mushroom surprise (first 8 s), then the evolution (next 7 s), then a quick trade (last 5 s).** | Surprise, payoff, social: that order sells the loop in one breath. |

## 2. 🆓 How to get the MOST out of free workers (what the record says, 📖 + 🧪 today)

1. 🔪 **One unit per job.** One file, one op, one row shape. (The skill's rule: a big brief produced nothing; the same content split into units wrote everything.)
2. 🧮 **Compute the truth first** (HAND VALUES from the real source, not from memory) and put them in a file only the **judge** sees.
3. 🧪 **Test the judge before the worker.** Today each data judge accepted a correct file I wrote and rejected 2 to 4 planted errors. (One judge was wrong on its first try: it counted columns off by one and rejected my own correct file. That is exactly why it is tested first.)
4. 🧱 **Put the judge in an awk file or an inline command; never in the worker's reach.** A worker-written fixture is not an oracle.
5. 🍃 **Run them on the Mac, up to 3 at a time**, niced. This machine stayed at a load of 1.0 to 1.3 while three jobs ran; the Mac rose from 1.7 to about 2.5.
6. 🪜 **Use a model fallback list, and reorder it by measured accept rate.** Today the first model returned nothing on 5 of 5 jobs (🧪); the second accepted two of three data jobs; one needed the third. 🎲 Put `iceman-free` first tomorrow.
7. 👀 **A human (or Claude) reads every line after the judge.** The judge cannot see a robustness hole.
8. ✍️ **What stays with the supervisor:** anything that edits the live ledger op (`title_op`), the engine, shared C, and the decisions. Workers get **data modules and small pure ops with hand values**.
9. 📒 **Record every attempt as a row.** 🔴 Not possible today: `oc_job_op` writes no ledger (see the ML-team briefing, section 4). Adding that is the first step toward the attrition model.

## 3. 🗺️ The module map

Legend: 🧪 RAN and accepted · ⏳ running · 📋 specified, not yet run · 🛠️ mine (touches the live ledger or shared C)

| # | Module | Kind | Who | Judge | Status |
|---|---|---|---|---|---|
| M1 | `terumon.pdl`: 4 species + 4 stages | data | free worker | awk + hand values from the real seed stats | 🧪 **ACCEPTED** (2nd model, `iceman-free`); installed |
| M2 | `mushrooms.pdl`: 6 mushrooms | data | free worker | awk rules (kinds, ranges, word counts) | 🧪 **ACCEPTED** (3rd model, `big-pickle`; the 2nd model's file failed the judge); installed |
| M3 | `rivals.pdl`: 5 named rival clones with style weights | data | free worker | awk rules (own style 80 to 100, others 5 to 40) | 🧪 **ACCEPTED** (2nd model); installed |
| M4 | `terumon_op.c`: stage lookup + feed (good, bad, weird swap, clamp 1..99) | pure op | free worker | build `-Werror` + 14 hand-value lines incl. refusals | 🧪 **ACCEPTED** (2nd model, `iceman-free`); I read all 233 lines; **1 hand fix** (an unknown mushroom kind or stat name printed unchanged stats with exit 0; now exit 3); installed in `ops/` |
| M5 | `trade_op.c`: price, 5% rake, gifts, never the last terumon | pure op | free worker | build `-Werror` + 11 hand-value lines incl. refusals | 🧪 **ACCEPTED** (2nd model, `iceman-free`); I read all 75 lines; **1 hand fix** (no upper bound, so `price*rake_pct` could overflow int64; every input above 10^12 is now refused with exit 2); installed in `ops/` |
| M6 | `rival_pick_op.c`: weights + a legal-verb list + a seed → one verb (deterministic) | pure op | free worker | hand values on 3 personalities | 📋 next |
| M7 | `mushroom pack 2`: 20 more mushrooms (rarity tiers) | data | free worker | same awk, extended | 📋 next |
| M8 | `games/mothra-base/` concept-bank folder: personalities and loss rows | data | free worker | the concept-bank format check | 📋 needs a format sample |
| M9 | Film beats: 3 captions + a share-card line | data | free worker | length and shape | 📋 next |
| M10 | Tutorial lesson rows for the loop | data | free worker | the tutorials case | 📋 needs a sample lesson |
| M11 | `title_op` verbs: `adopt`, `feed`, `evolve`, `trade`, `legal` | ledger op | 🛠️ me | hand-value case `title_terumon`; hash-chain replay | 📋 after M4, M5 |
| M12 | Adopt page and terumon stats page (menu pages from data) | data + page | free worker drafts rows, 🛠️ me installs | `room_op` build + a page case | 📋 after M11 |
| M13 | Phases table: the scripted 10-minute run (about 12 steps) | data | free worker | replay passes the ledger check | 📋 after M11 |
| M14 | `selfplay` game folder and the score line | data + case | 🛠️ me + worker | `selfplay` regen check | 📋 after M13 |
| M15 | `JOBROW` writer inside `oc_job_op` | shared C | 🛠️ me (a free-worker try failed: output named like the input, see section 8) | case `oc_job_jobrow`, 10 of 10 | 🧪 **DONE** 2026-12-25 |

## 4. 📈 What happened today (🧪 RAN, honest)

| Job | Models tried (in order) | Accepted by | Hand fixes by me |
|---|---|---|---|
| M1 species | subq-savant (no output) → iceman | `iceman-free` | 0 |
| M2 mushrooms | subq-savant (no output) → iceman (judge failed) → big-pickle | `big-pickle` | 0 |
| M3 rivals | subq-savant (no output) → iceman | `iceman-free` | 0 |
| M4 / M5 | subq-savant (no output) → … | M4 and M5: 2nd model `iceman-free` each | 1 each (a refusal the judge could not see) |

**Lessons:** the first model in the list wrote nothing five times out of five; the judge, not the worker's word, decided every acceptance; installing an accepted file is a copy plus a case run, nothing else.

## 5. 🔗 References
`16.game/TEN-MINUTE-LOOP-CLONE-TO-FRONTIER-TERUMON-AND-TRADE-PLAN-2026-12-25.md` · `17.ai/FREE-WORKERS-HARNECIENT-HACK-ATTRITION-AND-HAI-CLI-FOR-THE-ML-TEAM-2026-12-25.md` · recipes and judges in `@.apps/0_the_title_screen/jobs/tm_*` · the free-worker skill `.claude/skills/cline-free-worker/SKILL.md`.

## 6. 🧪 The case (RAN 2026-12-25)
`terumon_loop` (`&.widgits/_shared-lib/harness/cases/terumon_loop.pdl`): **12 pass, 0 fail**. Both ops build with `-Wall -Wextra -Werror`; `terumon_op` matches 15 hand values; `trade_op` matches 11; the two holes found by reading (unknown kind or stat; int64 overflow) are refused; the installed species rows equal the real seed stats; mushrooms and rivals pass their rule judges; **two negative controls** (a planted stat error, a renamed rival) fail the judges for the right reason (I re-ran the same commands by hand and printed the exit codes).

## 7. 🧯 What this shows, in one paragraph
Five modules, **five accepted**, in 2 to 3 attempts each, all `$0.00`, run on the Mac with this machine at a load of about 1.0 to 1.3. The judge alone would have shipped two real defects (a silent no-op and an overflow); **reading the code found both**, so the human step is not optional. The first model of the list wrote nothing five times out of five, so reorder the list. The ledger of these attempts is still hand-copied into this table because `oc_job_op` writes none (module M15).

## 8. 🧪 Module M15 (the JOBROW ledger): a free-worker FAILURE, recorded
Four models (iceman, big-pickle, deepseek, hy4) all failed the judge; the last draft failed only on one ignored `system()` result, which looked like a one-token fix. **I read it and rejected it anyway:** the worker had replaced the whole runner and **changed its command line** (`<plan|run> <recipe> [house]` instead of `<recipe> plan|run <house>`), and its notes said it "reconstructed the program from the compiled binary". Cause: **my recipe named the output file `oc_job_op.c`, the same as the input, and the runner deletes the output name before each attempt, so no worker ever saw the original.** Rules: (1) an output file name must never equal an input name; (2) a diff job should ask for `<name>_new.c` plus a diff. I then wrote the 27 changed lines by hand; the permanent judge is the case `oc_job_jobrow` (strict build, `plan` writes no row, accept, no_output and judge_fail verdicts, the Mac tag, no folder created, the 2000/1500 cap, a negative control). A first failure of that case was my own fixture (two redirects on one command made an empty file), not the op.
