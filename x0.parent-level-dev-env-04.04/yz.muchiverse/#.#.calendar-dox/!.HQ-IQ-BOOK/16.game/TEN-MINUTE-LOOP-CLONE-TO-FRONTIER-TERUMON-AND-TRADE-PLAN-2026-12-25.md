# 🍄 The 10-Minute Loop: NEW CLONE → Frontier → Terumon → Trade (a fun-first plan)
*2026-12-25 · Claude (Sonnet 5.5) · owner's brief: "the playtesters are the attrition model; free models and FSMs play it through harnesses; focus on a 10-minute game of trade and terumon; the clone game is the Mothra Base title game; the clone goes to the frontier; think fun and rabid love, not dollars."*

> 🏷️ 📖 READ = from a house doc · 🔢 COUNTED = I ran a count · 🎲 GUESS = my design call, yours to change · ❓ UNKNOWN.

---

## 1. 🗺️ The flow the docs and you describe (all 📖 READ unless marked)

```
 🎬 Title screen  ──NEW CLONE──▶  🌍 Earth (one open world)  ──🚁 helicopter or ⛵ boat──▶  🏝️ the FRONTIER city island
 (options.pdl:                    spawn at Mothra Base                                         mall, hotel, airport, cars, planes
  NEW CLONE / LOAD CLONE /        (the ONE allowed teleport)                                   the four terumon wander here
  CENTROID)                                                                                    (Ember 🔴 Glacine 🔵 Murmur 🟣 Solvent 🟢)
                                                                                                   │
                                          🌌 CENTROID = the shared nexus where clones of every instance meet; trades there are gated by a RULE row
```
Sources: `16.game/MAIN-GAME-START-ON-EARTH-TRIANGLE-CITY-ISLAND-AND-CENTROID-NEXUS-DESIGN-2026-12-21.md` (the flow, "one world, no page teleport", Centroid as the nexus, "what may be traded there is a RULE row"), `16.game/TITLE-SCREEN-LAYERS-MOTION-LIVE-DRIVER-AND-MISSIONS-HOW-TO-2026-12-13.md` (the in-house base), `@.apps/0_the_title_screen/frontier_cast.pdl` (Ava, Asa and the four terumon on the frontier page).

## 2. ✅ What already works (graded, in the house)
| 🧱 Piece | Evidence |
|---|---|
| 🧾 A hash-chained **clone ledger** (`clones.ledger`: CLONE_NEW, POS, missions, tears, vehicles recovered, BUSTED / KO to jail or hospital) | cases `title_op` 23, `title_driver` 23, `title_step` 17, `title_cars` 28, `title_arrest` 14 |
| 🚁 Missions that pay **tears**; menu **pages** built from data (`room_op`); a key driver that plays like a person | the how-to doc, sections 5 to 10 |
| 🏝️ A frontier page with real shapes (mall, hotel, cars, planes) and a cast that includes the four terumon | skill `board-fast-driving` and `frontier_cast.pdl` |
| 🪙 A creature-and-trade rule set that is graded: LIST, BUY, TRANSFER, auctions (5 percent rake), a ranked ladder E to S, 10 species | harness `web_chain` 97, `tear_offline` 152, `tear_on` 51 (📖 reader report) |
| 🤖 A self-playing harness with personalities from data | `selfplay_op` (case `selfplay` 13), today wired only to the WU sim |

## 3. ❌ What is missing (🔢 COUNTED by the readers: nothing was run)
1. 🍄 **No terumon verbs exist in code.** Terumon are four named pets with seed stats (HP 20; ember atk 6, glacine def 7, murmur mat 8, solvent agi 8); the care loop (hunger, clean, energy) and shapeshift are design only.
2. 🍄 **The "mushroom plus thumbs" idea is a one-line example in NIGHT 31**, not a design. Good news: in that same lesson a harness verdict replaces the thumb, so **the stat change a mushroom causes IS the thumb**. No new "thumbs" verb is needed.
3. 🔁 **Nothing plays the in-house title game by itself** except the scripted driver.
4. 🌌 **Centroid trade is a design (goal G6), not built.**

## 4. ⏱️ The loop, minute by minute (🎲 my design; edit freely)

| ⏰ Min | What the clone does | 🧩 Built? | 😍 The moment of love |
|---|---|---|---|
| 0:00 | NEW CLONE: a cutscene line, arrive at Mothra Base with 20 tears | ✅ | "I exist, and I have a name" |
| 0:30 | Take **Mission 1** from the helicopter tablet; go | ✅ | a clear first goal |
| 2:00 | 🚁 Ride to the **frontier**; the island loads with the four terumon wandering | ⚠️ page exists; the ride is a move or a scripted hop | "they were just there, alive" |
| 3:00 | **Adopt** one terumon for tears (a menu page like the vehicles page) | ❌ new data page + verb | choosing between four colours |
| 4:00 | **Feed it a mushroom** from the mall: a random mushroom with a hidden effect (good, bad or weird); its stats change in front of you | ❌ new verb + RULE table | 🎰 surprise: "did I just poison it?" |
| 5:30 | **Train or compete** at the rank-E arena rival (numbers exist: entry 10, prize 60, rival power 90) | ⚠️ rules exist in TEAR-IT; port to a base verb | a win you earned |
| 7:00 | **Evolve** at level 3: the terumon visibly changes (stage scale 70 → 85) | ⚠️ looks table exists | 💥 the screenshot moment |
| 8:00 | 🌌 **Centroid:** meet a rival clone (an FSM agent with a personality), **trade** terumon or tears (rule-gated) | ❌ | haggling with a character |
| 9:30 | A one-line **score** (tears, terumon power, trades) and an auto-**replay film** | ❌ | something to share |

## 5. 🎯 The "fun and love" scorecard (replaces dollars for this focus)
`Score = (3·Fun + 3·Love + 2·AgentPlayable + 2·Ease) ÷ 50 × 100`, each 1 to 5 (🎲 GUESS). **Love** = how much a stranger would show it to a friend.

| Rank | Score | F L A E | Feature |
|---|---|---|---|
| 1 | **90** | 5 4 5 4 | Mushrooms: a feed verb in the base ledger with a table of mushrooms whose hidden effects are good, bad or weird (the stat change is the thumb; numbers in RULE rows) |
| 2 | **84** | 5 5 3 3 | Evolution moment: a terumon visibly changes at levels 3, 6 and 10 (the looks table already has the stages) |
| 3 | **84** | 4 4 5 4 | Rival clones: named FSM agents at the base who run missions, get busted, and trade (personalities: haggler, hoarder, collector) |
| 4 | **84** | 4 4 5 4 | Clone-to-clone trade and gifts of terumon and tears (ledger rows, graded by a hand-value case that totals before and after) |
| 5 | **82** | 4 5 3 4 | Rarity: rare colours and a daily mushroom |
| 6 | **80** | 4 4 4 4 | Adopt a terumon at the base for tears: a new menu page built from data like the vehicles page |
| 7 | **78** | 4 5 3 3 | Auto-made 20-second replay film and a one-line share card from the ledger for GitHub and Twitter (film tools exist) |
| 8 | **74** | 4 5 2 3 | Terumon wander the FRONTIER island and mirror the ones you really own (ledger to projection; the cast of four already wanders on the frontier page) |
| 9 | **72** | 3 3 5 4 | A scripted 10-minute run table plus a self-play case that prints a score line (tears, terumon power, trades) |
| 10 | **66** | 3 4 3 3 | Web play page runs the same loop (mothra-web play.html, offline mode today) |
| 11 | **60** | 3 3 4 2 | Care needs with soft consequences: hunger, clean, energy (design only today) |
| 12 | **48** | 1 1 5 4 | Enabler: a legal-verbs listing for any clone state (title_op legal), the interface FSMs and free models play through |

## 6. 🤖 How the attrition model plays it (the playtester)
- 🎮 **Interface:** `title_op legal <clone>` prints the legal verbs and arguments for the clone's current state (the pattern `bots_op legal` already uses). A free model picks one line; a **FSM** picks by personality weights; a **person** uses the real window. All three write the **same ledger rows**.
- 🧠 **Personalities as data** in `&.widgits/concept-bank/data/games/mothra-base/`: *explorer* (visits everything), *hoarder* (saves tears), *gambler* (always the strange mushroom), *haggler* (trades first), *collector* (one of each colour).
- 📏 **The loss is the harness verdict:** a session scores tears gained, terumon power, successful trades, and **a penalty for a refused or wasted verb**. `selfplay_op` already does seeded play, hill-climb epochs and a `regen` replay check.
- 🔬 **The attrition KPI:** per task family (choose a verb, pick a mushroom, price a trade) the share served by **rules/FSM**, then **in-house model**, then **free API**, then **a person**. That is the "path to in-house" in one chart.

## 7. 🔨 Smallest steps (each is one op, one case, or one page; no chain-format change)
1. 📋 `title_op legal` + a case (hand values: a fresh clone has exactly N legal verbs).
2. 🐣 `terumon.pdl` data: four species rows from the seeds + an **adopt** page and verb (ledger row `ADOPT`).
3. 🍄 `mushrooms.pdl` (6 rows, RULE numbers) + verb `feed`; case with hand values and a negative control (a bad mushroom lowers a stat).
4. ✨ Evolution stages from the existing looks table: stage changes at levels 3, 6, 10 (a projection of the ledger level).
5. 🤝 `trade` verb between two clones with a **before = after totals** case (the `pet_trade` pattern), and the Centroid rule row `trade_allowed`.
6. 🧪 One `play/phases` table of about 12 steps + a `selfplay` game folder; run three personalities; print the session score.
7. 🎬 A replay film + share card from the ledger (film tools exist).
Every rule is an **op** with **RULE rows** and a **harness case** (house rule D92), the ledger is the only authority, and each step is a good job for a **free worker** with the pack and template, judged by script.

## 8. ❓ Questions only you can answer
1. 🌍 When you say "the clone goes to the frontier": by **helicopter from the tablet**, by **boat**, or at **NEW CLONE directly** (the 12-21 design says spawn on Earth)?
2. 🍄 Mushrooms: what should the **good, bad and weird** ones do? (My guess: +stat, −stat, swap two stats.)
3. 🎨 What does a terumon look like when it **evolves**: same colour bigger, a new shape, new colours?
4. 🤝 Trade: **terumon for terumon**, **for tears**, or both? Can a terumon be given away for free?
5. 🌌 Centroid: should the first version be **two FSM clones on this machine** meeting, before any network?
6. 🧑‍🤝‍🧑 Who are the first **named rival clones** (names and a one-line personality each)?
7. ⏱️ Is **10 minutes** a hard limit for the demo, or the length of the first good run?
8. 💬 Which of "wow" moments do you want in the 20-second film: the **mushroom surprise**, the **evolution**, or the **trade**?

## 9. 🔗 References
`16.game/MAIN-GAME-START-ON-EARTH-...-2026-12-21.md`, `16.game/TITLE-SCREEN-LAYERS-MOTION-LIVE-DRIVER-AND-MISSIONS-HOW-TO-2026-12-13.md`, `08-roadmap/SPRINT-MOTHER-BASE-HUB-TITLE-SCREEN-AND-FIELD-TRIP-TOWN-2026-12-12.md`, `08-roadmap/design-docs/terumon-dev/TERUMON-SPEC.md`, `16.game/TERUMON-SHAPESHIFT-AND-EVOLUTION-TREES-DESIGN-2026-10-27.md`, `16.game/TEAR-IT-RANCH-ARENA-TEAR-OFF-TEAR-ON-HOW-TO-USE-2026-11-24.md`, `17.ai/META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md`, NIGHT 31 (the mushroom example) in `1-1.HARNECIENT.SMOL`.
