# 👻 The product: drop-in, trainable AI entities, and the gym that raises them
*2026-12-25 · Claude (Sonnet 5.5) from the owner's own explanation in this session · 🏷️ OWNER = the owner's words/decision · 📖 READ · 🔢 COUNTED · 🧪 RAN · 🎲 GUESS/DESIGN · ❓ UNKNOWN. This replaces the framing of the 2026-12-25 scorecard (see section 9).*

> 💬 **Owner, 2026-12-25 (OWNER):** "the product is almost an AI engine drop in for games and businesses ... like you might have different pac-man AI, that you may want to use the 'pink ghost' for one game ... like RPG Maker / Mario Maker you can just drop in AI enemies. I want to sell those 'AI enemies' as a product and also have users create and sell their own on our platform. Everything else is just a demo / environment / gym for them. They are like digipets and need food, real estate etc, that will be farmed from simulations and give players value who want to use these for gaming / trading. It all feeds from the AI value. The promise is: **AI you can train / modify / use for whatever you want without a PhD, using our gamified platform.**"

## 0. 📍 Scope decision (OWNER, 2026-12-25, later): in-house value first
> 💬 "This is an in-house value tool first. Stop worrying about out-house so much. Agents is more than enough. The PhD claim is a UX claim you and I will make first."
**What this changes:** (1) the first customers are **our own agents and the owner**: an entity that makes our own work cheaper and better is already the product working; (2) the first test of "no PhD" is **the owner and Claude raising an entity by playing**, not a stranger; (3) the marketplace, creator payouts, terms, tax and outside customers are **LATER and outward**: they stay in the doc as direction, not as work; (4) the audience of every doc, op and case is an **agent** (stable verbs, deterministic replay, a ledger row for every attempt); human UX comes after agents can use it. Roadmap items marked *(outward, later)* below are not scheduled.

## 1. 🎯 The product in five lines
1. **The unit of sale is an *entity pack*:** a small, inspectable bundle (brain + needs + verbs + training history) that a host game or business tool drops in to drive a character or an agent.
2. **Buyers** drop it into their own game or tool. **Creators** train or modify packs on our platform and sell them. **The platform** takes a share (terms ❓, later).
3. **The promise is "no PhD":** you raise an entity by playing (feeding, training, resting, competing), not by writing a model.
4. **Everything else is the gym:** games, the arena, the 10-minute loop, the phones, the chain are *environments and demos* where entities are trained, rated and shown off. **Entities are general agents** (Asa, Ava, terumon, clones: mined or traded) that fight in PvP armies or do work (level building, game-dev homework, chat, marketing, content): see section 1b.
5. **The economy follows the AI:** entities "eat" and "live somewhere" (food, real estate); those are farmed from simulations and carry value for players who want to use them for gaming or trading. 🎲 DESIGN (needs, pets-as-wallets and the arena economy exist as separate designs; they are not yet joined to a pack).

## 1b. 🪖 Entities are AGENTS with two jobs (owner, same day, OWNER)
> 💬 "Asa, Ava, terumon, clones etc. are all AI agents that users mined or traded, and are training in their army for chimochio PvP games, or just to do their own level building, game-dev homework, chatting, marketing, content creation, whatever."
So an entity is not only a game enemy. It is a **general agent that a user owns, trains and deploys**:
| | **Play mode** (the army) | **Work mode** (the job) |
|---|---|---|
| What it does | fights, races, trades, competes in PvP (chimochio and the AOW family: 📖 the older TPMOS textbook calls them "bots that run their own scripts to navigate, mine, and fight") | takes a bounded task: build a level, do game-dev homework, chat, write marketing, make content |
| Who judges | the arena and the harness (a win, a rating) | a task judge, the same pattern as our free workers (a task file, hand values, a script that says pass or fail) |
| What it earns | rating, rank, EXP, loot | accepted results, EXP in a skill, a reputation row |
| How you get one | **mined** (pets as wallets mining cones, 📖 `project-pet-chain-economy`) or **traded** (`trade_op`, the arena auction) | the same |
| Where it lives | an army roster: the party order is a ledger row (📖 hai-pal guide in AGENTS.md) | the same roster, a different assignment |
🔑 **The pipeline we just built IS work mode for our own agents:** a task file, a worker, a judge, a ledger row per attempt (`JOBROW`), accept rates per model. A user's Asa or terumon doing "level-building homework" is the same loop with a gamified face: the verdict feeds EXP and weights. This is why the free-worker work and the entity product are one story, not two.

## 2. 🧩 What an entity pack is (🎲 DESIGN v0, built from parts that already run)
| Part | What it holds | Today's nearest real thing |
|---|---|---|
| `entity.pdl` | name, version, creator key, licence, the games it declares support for | the pet and wallet rows of TEAR-IT (📖 `16.game/TEAR-IT-WEB-WALLETS-HANDOFF-2026-11-30.md`) |
| `brain.pdl` | the policy: an FSM (states, transitions) with **weights** per style or concept, plus a seeded tie-break so it is deterministic | `rivals.pdl` plus **`rival_pick_op`** (🧪 RAN, case `rival_pick` 7/0): five styles, `score = weight*10 + hash noise`, the first best wins |
| `verbs.pdl` | the verbs it understands, mapped to the host's legal verbs (the host lists what is legal *now*; the entity only ever picks from that list) | `bots_op legal` and `selfplay_op` (📖 READ, `@.apps/bots`, `&.widgits/_shared-lib/ops`), the hai `/act` allow-list that PROPOSES and never runs |
| `needs.pdl` | hunger, rest, home (food and real estate), decay per tick | 📖 `08-roadmap/design-docs/ENTITY-NEEDS-AND-CARE-DESIGN.md` (**DESIGN ONLY**) and `hunger/energy` in the pet state files |
| `train.pdl` | the **learning rule**: which actions feed it, how a verdict changes weights (Laplace counts) | `terumon_op` feed (mushrooms change stats, 🧪 RAN) and the harness-as-loss rule (📖 META-STRATEGY section 3) |
| `receipt.txt` | a hash chain of every training row, so a buyer can see where the brain came from | `title_op` hash-chained ledger (📖 `@.apps/0_the_title_screen/ops/title_op.c`), the chain receipts |
**The drop-in contract (the thing to design first):** the host gives `observation + legal verbs + seed`; the pack returns **one verb**; the host does the acting. Same pack, any game that supplies those. `rival_pick_op <rivals> <id> <seed> <verb:style,...>` is *already this contract in one line* (🧪 RAN).
**Why data-only matters:** a pack is data plus a fixed engine, never code from the creator. That gives a safe marketplace (nothing a stranger uploads can run), cheap CPU play, and deterministic replay for rating and audit. 🎲

## 3. 🧪 What already exists, honestly
| Piece | State | Evidence |
|---|---|---|
| Deterministic droppable "personality" (pink ghost shape) | **built, one instance** | `rival_pick_op` 150 lines, hand values from an independent oracle; five rivals; picks vary with the seed (3 different verbs over 4 seeds) |
| Training signal as a game verb | **built, tiny** | `terumon_op feed`: 26 mushrooms (good, bad, weird) change stats; case `terumon_loop` 17/0 |
| A judge that scores behaviour | **built for the factory, not yet for entities** | 773+ harness cases; the free-worker accept rate; no *entity-vs-entity* rating yet |
| Self-play with personalities | **built for one game** | `selfplay_op` (13 checks), wired only to the WU sim |
| Rated arena and economy | **built for pets** | `web_chain` 97, `tear_offline` 152, `tear_on` 51; rank ladder E to S; 5% auction rake |
| Needs, food, real estate | **design only** | the needs doc says "Nothing here is built" |
| The factory that builds modules cheaply | **built, now measured** | 8 free-worker modules accepted, `JOBROW` ledger live (first three rows), first accept-rate table |
| Concept bank | **built as data** | 81 spoke files, 17 masters; **only about 20 outcome rows exist**, so nothing is *learned* from it yet |
| Real learning (weights changing from outcomes) | **not built** | no Laplace update runs on a pack today; tomom is a toy (loss barely under uniform) |
🔑 **The honest summary:** the *shape* of the product exists in miniature (a deterministic pack picker, a training verb, a hash-chained ledger, an arena, a factory). The two things that make it a product are not built: **learning from verdicts**, and **the same pack running in a second game**.

## 4. 🧭 Roadmap in product order (🎲 my ranking; the first three prove the claim)
| # | Step | Proves | Measure that can fail |
|---|---|---|---|
| S1 | **Write the pack contract v0** (files above, the host call, the legal-verb list) and move `rival_pick_op` behind it as `entity_pick_op`, no behaviour change | the unit of sale exists | the existing 30 hand values still pass byte for byte |
| S2 | **The pink-ghost test: one pack, two games.** The same pack drives the rival in the title game and an enemy in a second tiny game (a pac-man-like maze or the Teario snake) through an adapter row only | "drop in" is true | a harness case: same observation and legal list gives the same verb in both hosts; swapping the pack changes the behaviour in both |
| S3 | **Learning that a stranger can see:** the arena or the host verdict updates the pack's weights by a Laplace rule (`train.pdl`); a graph of win rate against opponents over games | "train without a PhD" | win rate of a trained pack beats its untrained self on held-out seeds; hand values for the update |
| S4 | **Rating:** an Elo-style rating per pack from harness-judged matches (the arena rows already exist for pets) | buyers can compare entities | ratings reproduce from the ledger alone |
| S5 | **Needs and home:** food and a place, farmed from a simulation tick, tied to the pack's receipt | the digipet economy | a pack left unfed loses a stat by a rule row, replayable |
| S6 | *(outward, later)* **Creator path:** edit a pack's weights in a gamified screen; export; a listing row with the hash and receipt | users make and sell | a stranger test: someone who has never seen the repo changes an entity in under 10 minutes |
| S7 | **Cost per accepted module** (tokens and seconds in every `JOBROW`) | the factory's own margin | tokens stop being `na` |
| S8b | **Work mode:** an entity takes ONE bounded job (a task file plus a judge, for example a level-building task judged by the existing level checks), earns EXP on an accepted result and loses on a rejected one; the army roster assigns it | agents are workers, not only fighters | the accepted-job rate of a trained entity beats its untrained self on held-out tasks; every attempt is a `JOBROW` |
| S8 | *(outward, later)* **Marketplace and terms** | selling | ❓ needs legal and tax advice; not engineering |
The 10-minute loop (mushrooms, evolution, trade) is **S3 in costume**: the mushroom is the training signal, evolution is a policy upgrade, trade is the marketplace. That is why it was the right demo to build first.

## 5. 🧠 "Augmented FSM, attention, RL concept banks": the claim, split into tests
| Idea | What it means here | Smallest test that could fail |
|---|---|---|
| **Augmented FSM** | states and transitions carry learned weights, not hard-coded ones | S3 above: trained beats untrained on held-out seeds |
| **Attention** | the entity looks at the *relevant* few concepts for the current observation (weighted retrieval over the concept bank), not all of them | held-out goals: weighted retrieval beats a flat keyword baseline (the router already scores 18 of 20 held-out, but only about 53% on teacher-written phrasings, 📖 META 8d) |
| **RL** | a verdict changes weights, repeatedly | the Laplace update of rival weights from arena results, with the loss curve recorded |
| **Concept bank as the model** | the bank is the long-term memory; the FSM is the working policy | ❓ owner to confirm that this, not a neural net, is the intended end state |
All four are cheap, CPU-only and each has a number that can go the wrong way. 🎲

## 6. 🛡️ Why the factory work belongs in this story
The free-worker pipeline is how *we* build packs, environments and adapters cheaply (8 modules accepted, 0 dollars, a ledger of every attempt). The same pattern is what the **customer** gets: draft, judge, repair, record. "AI you can train without a PhD" and "our own modules come from free workers under a judge" are the same mechanism at two scales. 🎲

## 7. ⚠️ Risks and unknowns (not to be softened)
1. *(outward, later)* **No customer evidence yet.** No one outside has dropped a pack into anything. S2 is the first test. ❓
2. *(outward, later)* **"Is a weighted FSM AI?"** Buyers may compare against LLM-driven NPC middleware. Our differentiators (deterministic, cheap, auditable, trainable by play, runs on CPU) are plausible and **unmeasured**. 🎲
3. **"No PhD" is a UX claim**: the owner and Claude test it first, on ourselves (raise an entity by playing); a stranger test comes later (S6).
4. **The economy is design only** (food, real estate, trading value): do not describe it to users as working.
5. *(outward, later)* **A marketplace has obligations** (terms, content rules, tax, licences for creators). That is advice for a lawyer and an accountant, not for this repo. ❓
6. **Cost is unmeasured:** tokens are `na`; the cheap-worker claim is true in dollars today but not yet in a per-module margin (S7).
7. **My own bias:** I am an AI scoring an AI-first plan. Re-ranking the old scorecard with an explicit AI-leverage factor at weights 0, 1, 3, 5 left AI items at 6, 7, 9 and 10 of the top 10 (🧪 computed 2026-12-25), so the *order* was not far off; the real mistake was the **yardstick** (human person-months and a feature list), not the weights.

## 8. 🙋 Questions for the owner (open)
1. Is the end-state "brain" the **concept bank plus FSM with learned weights**, with a neural net only as an optional later layer? (section 5)
2. Which second game proves "drop in" fastest: a pac-man-like maze, the Teario snake, or something of yours? (S2)
3. *(later)* Do creators keep their packs private by default, with sale an opt-in action? (S6, S8)
4. Should packs ever hold *code* from creators (a power-user tier), or stay data-only forever? (section 2)
5. *(later)* Is a pack tied to a chain wallet (a pet is its own key) or is the wallet only the seller's? (S5, S8)

## 9. 🔁 What this replaces
The 2026-12-25 scorecard listed 27 paths with human-cost value and a feature-list view. Its **ranking** held up (section 7.7), but its **framing** did not: the top items there (agent playtests, attrition flywheel, agent-first front door) are now read as *S3, S7 and S2's environment*, not as separate bets. Treat that file as a research appendix. It is uncommitted on purpose (the permission layer blocked its commit earlier), so this document is the one to cite.

## 10. 🔗 References
`16.game/TEN-MINUTE-LOOP-...-PLAN-2026-12-25.md` and `...-DESIGN-CHOICES-AND-FREE-WORKER-MODULE-MAP-2026-12-25.md` · `17.ai/FREE-WORKERS-HARNECIENT-HACK-ATTRITION-AND-HAI-CLI-FOR-THE-ML-TEAM-2026-12-25.md` · `08-roadmap/design-docs/ENTITY-NEEDS-AND-CARE-DESIGN.md` · `16.game/TEAR-IT-RANCH-ARENA-...-2026-11-24.md` · `16.game/TEAR-IT-WEB-ECONOMY-MINING-FAUCET-COINFLIP-STORE-AUCTION-DESIGN-2026-11-30.md` · `17.ai/META-STRATEGY-ATTRITION-HARNESS-TOOL-USE-AND-CHEAP-BUILDING-2026-11-22.md` · ops `rival_pick_op`, `terumon_op`, `trade_op`, `selfplay_op`, `bots_op`, `title_op`, `oc_job_op` · memory notes *ecosystem soul* and *pet chain economy*.

## 11. 🎯 S2 host decision (from Grok's read-only survey, every line number re-checked by me, 2026-12-25)
Grok surveyed the two candidate second games (📖 `13.agent-coms/GROK/DELIVERY-2026-12-25-GHOST-HOSTS/HOSTS.md`; I re-read all eight cited lines in `game_core.c` and `rule_patrol.c`: they match).
| Candidate | Finding | Cost to host a pack |
|---|---|---|
| Pac-man maze | **does not exist** (`game_core` modes are track, snake, walk, platform; `game_new_op` kinds are ledger, realtime, editor) | a new game: grid, pellets, a ghost |
| **Snake** (`game_core.c`) | the move is already **one call**: the verb `turn` (lines 442 to 450) with a letter L, R, U or D; the legal set is the four letters minus the current heading and, when the length is above 1, minus the opposite (line 449); the observation is the `ui` block (line 523): cells, `snake_dir`, `snake_len`, `food`, `cols`, `rows_n`; walls solid or wrap (line 227) | **cheapest**: an adapter only |
| Teario walker (`rule_patrol.c` `rp_step`, called from `plat_step`) | the only true *enemy*, but it returns void and always flips at a ledge (line 23); no list of verbs | a new argument on `rp_step` first |
**Decision (🎲 mine, owner may overrule): host 2 is the snake's `turn` verb**, with a small adapter that tags each legal letter with a style (for example: toward the food = *collect*, away from walls and the body = *hoard*, toward unexplored cells = *explore*, a risky shortcut = *gamble*). `rival_pick_op` already takes `verb:style` pairs, so **the pack does not change; only the adapter is host-specific**. That is the drop-in claim in its smallest honest form.
**The harness case that makes it falsifiable:** run the snake for N ticks with a *collector* pack and a *hoarder* pack on the same seeds. Pass if the collector eats more food and the hoarder lives longer, and the same pack on the title game still returns its 30 hand values. If the two packs play the same, the claim fails.
**Honest limit:** the snake is the *player*, not an enemy. The enemy proof (the Teario walker) is the expensive follow-up. The title game's rivals choose trade verbs while the snake chooses moves; two genres through one contract is a stronger drop-in test than two games of one kind.
