# TMOJIO: an honest timeline, the roadmap, and where every source lives (2026-12-10)

Labels: **RAN** = run with the result seen. **READ** = read in a file today. **OPEN** = not built. **ASSUMED** = my judgement, not evidence.
Reviewed: `XO/^.ADS/TMOJIO-MARKETING.md` (59 lines). House `H` = `x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00`. BOOK = `x0.parent-level-dev-env-04.04/yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK`.

## 1. The honest verdict in five lines
1. The marketing page promises a world; what exists is a strong ENGINE and TEST HABIT (5,121 commits since 2026-08-25, 544 harness cases, 97 apps, READ from git and `ls` today) and ONE finished-rules board game, Teropoly.
2. "Quick competitive match on a 4x4 board, timed PvP, chat, badges" (the page's first priority) is **not built as a player product**. Chimochio / Chimichio Classic has no app in the house. The nearest asset is the imported map `map071` (see section 3), which is 42x52, not 4x4.
3. Built and tested: Teropoly engine M0-M7, M9 trading engine, M11 board page (BOOK `16.game/DESKOPOLY-CLASSIC-HOW-TO-PLAY-AND-DRIVE.md`); the TEAR-IT web chain with signed wallets, ranch, arena, store, auction (BOOK `16.game/TEAR-IT-WEB-WALLETS-HANDOFF-2026-11-30.md`); the Minecraft-like island rmmc (mining, crafting, fire, torches, plants, smelting data, metal ores since 2026-12-10).
4. Not built at all: BOTS, AOW, FFU, Expanse mode, shooter PvP, creator world sharing, cross-world entity travel, a human clicking the wallet in a real browser (the handoff says so itself).
5. The marketing page is honest about its own risk ("ambitious vision", "first priority is quick competitive play"). The roadmap below keeps that order.

## 2. How far we have come (dated, with evidence)
| Date | Milestone | Evidence |
|---|---|---|
| 2026-08-25 | first commit in this repo | `git log --reverse` |
| 2026-11-05 | TSOTS maps imported (98), lore and promise roadmap written | BOOK `22.lore-ip/`, `08-roadmap/ROADMAP-TEAR-IT-PROMISE-AND-TSOTS-2026-11-05.md` |
| 2026-11-08 | Teropoly auctions (case dsk_auction 57), trading engine (dsk_trade 113), board page (dsk_page 42) | BOOK `16.game/DESKOPOLY-...` rows M7, M9, M11 |
| 2026-11-24 to 30 | TEAR-IT Ranch, Arena, tear-off/on, signed wallets, one shared chain | BOOK `16.game/TEAR-IT-RANCH-ARENA-...`, `TEAR-IT-WEB-WALLETS-HANDOFF-2026-11-30.md` |
| 2026-11-26 to 12-10 | rmmc: first person, tutorials, guns, fire, car, plants, smelting + metals + ores | commits `895768933`, `471be8a48`, `f55a631c2` |
| 2026-12-09 | pipelines + own instances for agent managers (instance_op) | BOOK `17.ai/HOW-TO-PIPELINES-AND-OWN-INSTANCES-...` |
| 2026-12-10 | smelting lesson s3 drafted (not registered: no human has pressed its keys yet) | commit `2f1871e20` |

Map of the marketing page against the house:
| TMOJIO page promise | State |
|---|---|
| Chimichio Classic 4x4 timed PvP | OPEN (no app; map071 asset exists, 42x52) |
| Chat, forums, badges, community | partly: chat and IRC/forum windows exist (memory notes); badges OPEN |
| Collectible entities that travel | partly: pets as wallet-owned entities on the web chain (RAN, harness `web_chain_signed`); travel between modes OPEN |
| Story adventures (Adam, Eve, angels, sheep, cows) | OPEN as levels; the island rmmc is the Asa and Ava line (BOOK `16.game/RMMC-TUTORIAL-...`) |
| 2D and 3D levels, creator worlds | editor exists (rpg-edit, Teario-Make); sharing OPEN |
| Expanse (planets, naval, space) | OPEN; maps 064, 065, 066 are placeholders (section 3) |
| Voxels, water, ore, wood, machines | RAN on rmmc (ore, wood, trees, smelting); water/fire RAN (cases rmmc_fire 113) |
| Chemistry, biology, computing | chemistry concept bank + smelting data RAN; bones/blood/brains and wire/RAM/ROM OPEN |
| Blockchain ownership | built for pets (signed rows); other assets OPEN; the page's own disclaimer on value stands |

## 3. The maps you asked me to name (READ, exact names, so a reader can find them)
Source: `H/@.apps/piececraft-hq/pieces/system/maps/tsots/map071/` (each map folder holds `map.txt`, `cells.*`, `events.txt`, `extrusion.pdl`, `map.painted.png`); the list is `.../tsots/game.pdl` (row `desk_71_label | classic board4 plys`). The role table is BOOK `22.lore-ip/TSOTS-GAME-FAMILY-AND-LEVEL-MAP-2026-11-05.md` **section 2** ("The 98 imported maps by role"); the atlas with pictures-to-make is `22.lore-ip/MAP-ATLAS-VISUALS-LORE-AND-MAPS-TO-MAKE-2026-11-05.md`; the owner's own notes digest is `16.game/TSOTS-SECRETS-VISION-SUMMARY-2026-11-05.md`.
- **The classic (Chimochio) board:** `map071` "classic board4 plys" (42x52, 4 players). Siblings: `map017` "classic board" (42x52), `map016` "classic board MARS VERSION" (42x53), `map063` "Board game version" (42x52), `map052` "CLASSIC MODE" (17x13), `map053` "ONLINE APP", `map057` "ONLINE LOBBY (S)" (24x25). Caveat: the house docs say "chimochio 4x4" for the board of the old notes; I have NOT verified that map071 is that board (an earlier session viewed only its painted image). A human should look at `map071/map.painted.png` and `map017` before the page claims either.
- **Spelling:** the marketing page says "Chimichio", the owner's notes say "chimochio" (original file `TsotsNotesGlobal`, inside `TSOTS SECRETS]0003`). Pick one for public use.
- **The first story levels (Earth, Middle East, Moon, Mars):** the owner's story script is `Tsots story mode.js` (same secrets folder). Its beats: map 1 start (Lucky, Edge, the president), map 3 "over world, pakistan" (battleship, Gulf of Canaan, bar), 4 small town, 5 bar, 6 arms deal scam, 7 chase into the caves, 8 unlucky vision, 9 god delusion, 10 launch plateau, 11 inside saucer (recurs between moon and Afghanistan), 12 lunar hangar. The imported maps that match: **Middle East:** `003` Unlukky vision, `077` unlucky vision 2, `045` AFGANI TOWN, `010` empty afgani desert, `067` afgan hills, `006` RABBIT HOLE (91x36), `046` Rabbit hole caves. **Launch:** `047` launch plataue, `049` inside saucer. **Moon:** `008` Lunar hangar cut scene, `073` lunar city (28x73), `082` lunar roof, `085` LUNAR BLDG FIRST FLOOR TRADING. **Mars:** `030` mars, `031` landing hangar, `033` labs, `034` clone slums, `035` city square, `066` Mars xpans MMO, `048` mars final battle. **Earth:** no clearly named Earth map; `064` Ocean Expanse MMO and `001`-`002` are the closest (ASSUMED, check).
- Story-script numbers (map 1 to 12) are the OLD script order, not the imported ids; do not equate them.

## 4. BOTS and AOW (added 2026-12-10, owner request: playable quick versions, in house events AND html, on the ranch page)
Sources (READ today): `/home/no/Desktop/🧩️Piecemark-IT/中.SP_00.00/TTS_TSOTS+BOTSOV+AOW/` : `BOTS_Rules.txt` (2 KB), `AOW.Booty_Rules.txt` (2 KB), `bots&aow-edge-plan.txt` (a TTS session plan with Magister, Edge, Rahweh, Maxine; it plans voiced sessions, not game code).
- **BOTS (Battle of the Sovereigns):** 8x8, 16 pieces each, 13 piece types, 3 actions per turn, start 100 credits, blood tax (cannot pay = lose), win by killing the enemy Queen or bankruptcy. Gaps the rules leave to decide: attack ranges and success probabilities ("most attacks have a range and a probability" with no numbers), Market price rule, the Queen's Convert odds.
- **AOW (Armor of War: Booty Land):** about 25x25 islands, 4 players, one action per turn (move OR capital action), Tax 10 minus units owned, coin-flip combat table (Mech vs Capital 1 head, Jet vs Capital 3, ...), transports take a turn to enter, win by capturing all Capitals or economy. Gaps: island generation (a seed + the existing dust seed generator can do it), the 1200-token central treasury rule, the war bond and gold mine yields.
- **Build shape (design-choice test, house rule D92):** each rule is an OP; the game is data (rule rows with numbers) + events pages + a harness case; the ledger is the only state. Use `game_new_op <house> new <name> --kind ledger` (BOOK `16.game/GAME-FOUNDATION-GENERATOR-HOW-TO-AGENT-GUIDE-2026-11-09.md`) to start both from the shared `game_core`. A TWIN page in html reuses the same rule table the way `chain.js` and `tear_chain_op.c` do for the chain (one rule, two implementations, a parity case).
- **First slice of each (quick, not complete):** BOTS = board, moves, melee and ranged with a fixed hit table, bullets, blood tax, Queen win. AOW = a small 12x12 seeded map, Capital Tax and Production, Mech and Truck and Cruiser, coin-flip combat, capital capture win. Missing numbers get ASSUMED values written in rule rows and labelled, to be replaced by the owner.

## 5. The ranch page plan (menus and visuals first, chain later, as you said)
Live site files: `H/&.hq-apps/tearit-web/docs/` (index, ranch, arena, store, auction, chain, chat, wallet, help). Publishing rule (AGENTS.md): FILE BY FILE from a scratch clone, under the `tear-it` identity, never push without the owner. Add, as new pages and nav entries only (no chain wiring yet): `chimochio.html` (the board, using the painted image of map071 or a drawn 4x4 until checked), `levels.html` (first levels as a picture strip: Earth, Middle East, Moon, Mars using the maps of section 3, each with its name and id), `bots.html`, `aow.html` (menu, rules, a click-to-move toy board from the same rule table). Playability beyond hotseat is OPEN.

## 6. The roadmap (ordered; each step ends with something a person can see)
| # | Step | Done when | Who |
|---|---|---|---|
| 0 | Finish the smelting lesson s3 with a real human run, register, film | photos from pressed keys, mp4 | in progress (opencode + a debil run) |
| 1 | Decide the Chimochio board: open `map071` and `map017` PNGs, write the 4x4 rule as rule rows | a 1-page rule doc + decision log row | owner picks; I draft |
| 2 | BOTS quick slice in house (ops + events + case) | case passes with a sabotage control; a PNG of the board | opencode drafts ops, I judge |
| 3 | AOW quick slice in house | same | same |
| 4 | html twins + ranch pages (chimochio, levels, bots, aow) | pages open in a browser from the scratch clone, screenshots | opencode drafts, I judge; owner OKs the push |
| 5 | Levels strip: Earth, Middle East, Moon, Mars as playable rooms in the editor with the old story beats as event pages | one walkable level per world, a harness case each | long: weeks, one level at a time |
| 6 | Teropoly mutated to FFU (race win condition, action tokens, ninja classes, buffet board) | case per rule; FFU is OPEN today | after 2 and 3 |
| 7 | Entities that travel (one pet entity usable in two modes) | one pet enters a board match and an island scene | needs the owner's chain-key decision |
| 8 | Quick match product: timed PvP, lobby, badges, chat | two humans finish a match on two machines | needs cross-machine networking (OPEN, same-machine only today) |
| 9 | Creator tools, Expanse, shooter | not scheduled | far |
ASSUMED effort: steps 1 to 4 about one focused week with free workers; 5 is months; 6 about a week after 2 and 3; 8 is the real risk (networking, rating, anti-cheat). These are estimates, not measurements.

## 7. Artifacts a new agent will make: a visual guide (from the owner's lore prompts, READ)
Sources: `tearitco-VID-prompt.txt` and `tearitco-XT-lore` (TEAR_IT.co folder on the external drive), `ff-fu-IQ-a29-RULES` (FFU), BOOK `22.lore-ip/`.
| Artifact | Look | Must include |
|---|---|---|
| Characters / cover sheets | glossy manga with collectible polish, bright saturated colour, clean line, dramatic light, phi-spiral motifs | full body + close-up, house crest, power list, pet partner, a Tear-It stack example; age-appropriate, never explicit |
| Pogs | round, metallic edge, glowing soul core, power icon | one per power; stack height drawn |
| Cards | rectangular, pet or summoned entity in a dynamic pose | name, element, house |
| Dev-log video (10-15 s) | chibi tactical RPG, floating fortress over an asteroid, gold particles | 0-3 s enter, 3-7 s battles, 7-12 s reveal, 12-15 s end card "DEVELOPMENT IN PROGRESS" |
| FFU / Time Fu | night, outer space, alien ninja demons, gold and red architecture, pink cherry blossoms, time crystals; realistic for the commercial, anime for fights | boards: grid, chutes-and-ladders, 24-space Buffet loop; cut-out pieces |
| Level art | RPG Maker tiles from the imported maps; new Tear-It art is for NEW levels only | a PNG you opened and described |
Rule for every agent: real photographs of the real window, opened and described; a worker's "verified" is not evidence.

## 8. MY CHARA (added 2026-12-10, owner question: is it in the secrets, or must it be fetched?)
**Answer: the source IS in the secrets folder; nothing needs fetching.** Two files in `TSOTS SECRETS]0003`: `notesMyChara+-.swift` (1.7 KB, iOS note dated 2019-06-22) and `mychara.txt` (4.5 KB, the BLOCKFLIP 3D notes). The repo digest is `16.game/TSOTS-SECRETS-VISION-SUMMARY-2026-11-05.md` (mentions it; no dedicated design doc exists, so this section is the first).
What the notes say (READ): My Chara is NOT customizable like a full avatar: "a little Adam and Eve in the Garden of Eden", a small sprite you recolour (skin on a PNG template), a bio with favourite colour, shown on your profile after someone follows you, INSTEAD of a custom background image: "MySpace's revenge" as a mini game. You can own more than one and manage them like Pokemon attributes (a simplified Digimon/Tamagotchi). It is something to spend tokens on: buys a car and a house; PvP with others.
Economy (READ, 2019 prices in tokens): wood 500 (weakest), brick 1000 (average), stone 7500, metal 15000 (strongest and dearest). Eden herb: attack it (coin flips) and it turns into thin wood (2 flips), then log, then lumber (3 flips); lumber can be sold back at 50 percent, so mining and crafting is a job, graduating to luxury textiles and antiques; wood chain-explodes if blown up; a holy sword turns it to lumber at once. Seeds: 3 heads grow into a plant, 2 stay, 1 destroys, so "flip your way up to a house" (a gamble, not a guarantee). Property owners set a VISIT PRICE (a party ticket: pay once, go in and out for 24 hours, others can visit at the same time) plus real-estate sale. BLOCKFLIP 3D = the same rules, tiles and menus in 3D, no cars, house building and shootouts and block trading, Wolfenstein-style code as reference.
How it maps to the house (ASSUMED, my judgement): "single house, pared-down territory, social page" = one property per user, a profile page showing the chara, visitors, a visit-price row. We already have most pieces: the ranch pets (web chain), Teropoly rent logic (visit price is a rent variant), the rmmc voxel verbs (wood, brick, stone, metal now exist as blocks and smelting; metal ingots finally give the 15000 tier a meaning), and territory-mode maps `019`, `054`, `055`, `056` (section 3 caveat: roles from names only). Coin-flip combat is the same family as AOW (section 4): one flip table op can serve both.
Quick slice (OPEN, nothing built): `mychara_op` (recolour a template, bio rows), a visit-price rule row + `visit` verb with a 24 h pass in the ledger, the flip chain (seed, herb, thin wood, log, lumber) as ONE table of rows judged by a case, then a `mychara.html` page on the ranch site (menus and picture first, chain later). Add to the roadmap after step 3.
