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
| M6 | `rival_pick_op.c`: weights + a legal-verb list + a seed → one verb (deterministic) | pure op | free worker | independent awk oracle, 24 picks + 6 refusals, fixture with an all-equal rival | 🧪 **ACCEPTED** 1st model (`iceman-free`, 269 s); I read all 150 lines; **2 hand fixes** (a verb over 255 bytes was silently cut; an empty verb name or a doubled comma was accepted); case `rival_pick` 7/0 |
| M7 | `mushroom pack 2`: 20 more mushrooms (rarity tiers) | data | free worker | awk rules + names unique across all 26 + every stat at least twice | 🧪 **ACCEPTED** 1st model (61 s), 0 fixes; each row's text checked against its stats by hand; installed as `mushrooms2.pdl` |
| M8 | `games/mothra-base/` concept-bank folder: personalities and loss rows | data | free worker | the concept-bank format check | 📋 needs a format sample |
| M9 | Film beats: 3 captions + a share-card line | data | free worker | awk: 8, 7, 5 seconds, keywords, word counts | 🧪 **ACCEPTED** 1st model (24 s), 0 fixes; installed as `film_beats.pdl` |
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

## 9. 🧪 Batch 2 and the opencode-win32 merge (2026-12-25, later)
**Batch 2 (three more modules, all accepted by the FIRST model, `iceman-free`, after I moved it to the front of the list):** `mushrooms2.pdl` (20 mushrooms, 61 s), `film_beats.pdl` (3 beats of 8, 7 and 5 seconds plus a share line, 24 s), `rival_pick_op.c` (269 s). The first two needed no change. The op needed two refusals the judge could not see. Cases now: `terumon_loop` **17/0** (new data judges and negative controls, plus a feed using the new mushroom m7 from the merged file: hp+3 def+2), `rival_pick` **7/0**, `oc_job_jobrow` **10/0**.
**Honest counts so far (one session, 9 jobs and 18 model attempts on the Mac, all `$0.00`):** 8 modules accepted by a free worker (5 + 3), each read line by line; 3 defects found by reading that no judge saw (silent no-op on bad data, int64 overflow, a silently cut verb) and 2 more malformed-input holes; 1 free-worker job FAILED (the JOBROW writer, my recipe fault, written by hand).
**Open gap (found while testing):** `terumon_op` reads ONE mushroom file. To feed from all 26 mushrooms today you concatenate the two files (`cat mushrooms.pdl mushrooms2.pdl`); a clean fix is a MUSHROOM source list or a merged file generated from both. Not built.
**The merge:** `origin/opencode-win32` (77 commits: the DSR desk menus, ownership, daily prices, the Windows taskbar fixes) was merged into `claude` after a rehearsal in a scratch worktree (0 conflicts, both changed engine files syntax-checked). The live tree had uncommitted PLACE MODE hunks in `bv_render_3d.c` (not mine); I committed that one file as-is, labelled not-authored-here and not photo-verified, so the merge could proceed without risking them. **Still uncommitted in the owner's tree: the writer half of place mode** (`bv_menu_input.c`, `doom_stamp_op.c`). Live binaries were NOT rebuilt (the desktop is running): the new engine and taskbar code reach a window only after a gated rebuild and a new session.
**What a stranger would see now:** nothing yet. These are data and rule modules; the first screen the owner can watch is the adopt page (M12) after the `title_op` verbs (M11). That is the next step and it is mine (it touches the live ledger op).

## 10. 🧠 Learnings in one list (also in the free-worker skill and in memory)
1. Put the model with the best measured accept rate first (`iceman-free` 7 of 9 attempts; `subq-savant` 0 of 5, it writes nothing).
2. The runner takes ONE global lock: chain jobs, never launch side by side; a judge cannot call the runner.
3. An output name must never equal an input name (the runner deletes it before each try).
4. Test the judge on a correct file and planted errors before any worker runs; make the oracle independent of the worker; add a fixture where only the thing under test decides the answer (all-equal weights) and check it varies.
5. Read every line: judges proved hand values, reading found five holes in three ops. Typical worker holes: a silent no-op on unknown input, a fixed-size buffer that cuts silently, `strtok` collapsing empty entries, no upper bound before arithmetic.
6. Case runner: a bare `|` splits a row (use `\p`); two redirects leave an empty file; run a negative control by hand once and print the exit code.
7. Record every attempt: `oc_job_op` now writes `#.desktop/jobrows.txt`; today's first three live rows are `accept` on `mac` after 61, 24 and 269 seconds.

## 11. 🔁 The reframe (owner, 2026-12-25, later): read the whole loop as the product's tutorial
The terumon, Asa, Ava and the rival clones are **AI agents** that a user mines or trades for, trains (mushrooms, rest, practice), and deploys: to a PvP army (chimochio and the AOW family) or to **work** (level building, game-dev homework, chat, marketing, content). The product is the drop-in, trainable entity; the 10-minute loop is its first tutorial (mushroom = training signal, evolution = policy upgrade, trade = marketplace). `rival_pick_op` is the first droppable "personality" and `JOBROW` is the first work ledger. Full vision, pack contract and roadmap S1 to S8b: `17.ai/AI-ENTITIES-DROP-IN-PRODUCT-VISION-AND-ROADMAP-2026-12-25.md`.

## 12. 🔎 Grok's read-only review (DELIVERY-2026-12-25-TERUMON-REVIEW), checked by hand
Grok compiled scratch copies with address and undefined-behaviour sanitizers and sent four findings. **Every one was reproduced before it was accepted or rejected.**
| # | Grok said | Verdict | Action |
|---|---|---|---|
| 1 | a 1023-character stage line is dropped | ✅ real (an off-by-one against my own note that only longer lines are skipped) | buffers 1024 to 1026; a case with a 1023-character line |
| 2 | a huge mushroom delta overflows, prints `hp=1` | ✅ real | a delta outside -99..99 is a bad data row: refused, exit 3, no output; a case |
| 3 | the species judge accepts a space-separated file with hp 999 | ⚠️ only when called WITHOUT the `-F` separator the recipes pass | the judges now set their own separator; a space-separated file is rejected however called; cases |
| 4 | the mushroom and rival judges reject the real files | ⚠️ same cause: they exit 0 with the separator, 1 without | same fix; the real files pass called either way |
**Lessons:** (a) a judge whose answer depends on how you call it can give a false pass, so put the separator INSIDE the judge; (b) a reviewer agent should call a judge the way its recipe does (read the JUDGE row), and say how it called it; (c) the case suite caught my own careless `sed` that broke a different judge in the same pass, which is what the permanent cases are for; (d) **debil (10.0.0.16) is the Windows machine now**: scratch compiles go on this machine or the Mac. Cases: `terumon_loop` 22/0, `rival_pick` 7/0, `oc_job_jobrow` 10/0.
