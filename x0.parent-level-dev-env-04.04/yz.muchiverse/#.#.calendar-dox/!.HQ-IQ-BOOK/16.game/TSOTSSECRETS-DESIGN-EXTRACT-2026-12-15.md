# TSOTS Secrets — design extract (read-only digest)

Sources: `/tmp/opencode/chim-names/unzipped_TSOTS_SECRET/TSOTS SECRETS]0003/` (the `__.TSOTS SECRETS]0000/` copies of
every key file are byte-identical, verified by checksum; `__MACOSX/._*` ignored). Citations are `file:line` in that
folder, plus `Map071.json` event ids. **Nature of corpus:** most `.js` files are design-note pseudocode (often
syntactically invalid), not runnable logic; `PrototypePeice.js` is mostly stock RPG Maker MV classes. READ =
coded/commented as such; INFERRED = my extrapolation.

## 1. Classical Pieces mode

**Setup/sides.** `doubleboard = true` (`Tsots Classical Peices.js:10`); `teamking` (human/AI, "regal king and queen of
asgard") vs `teamclown` (human/AI) `:12-14`. Modes: `vscomputer` (p1 human/p2 AI), `Watch computer` (AI vs AI),
load-game restores `startPos.(x,y)`+statevars `:115-152,629-640`. 1P=vs AI, 2P=back-and-forth single controller
(`bck4inpt`), AI-vs-AI=debug `:380-392`; 3P/4P controller flags stubbed `:390-392`. Opener: "heads or tails u will play
lucky or sol" `:360`; "Lucky clock starts first when he moves he touches a peice" `:553`. `difficulty 1 - 100`
"artificially makes enemy peice stronger" (stat ratchet, not smarter play) `:19-20,210-217,423`; `time limit (1 minute 2
infinity)` `:21`.

**Roster** (`Tsots Classical Peices.js:833-1051`): 1 Lucky · 2 Sol (p2.1, "soul pen instead of tsots") · 2 GEM · p2.2
Princess Stella · 3 Smokey · p2.3 Death · 4 Queen's Guard Alpha Sinder · p2.4 Loki (Death's sister) · 5 Banker
(financial-collapse if dead `:901-907`) · 6 Captain (pilots ships/spaceships/airships, mileage, repairs) · 7 Maid/nun ·
8 Chef ("can turn smallfood(1) into bigfood(1)") · 9 Merchant · Alpha Sinder (leads clowns/clones, motivation+loyalty
aura) · King/Queen of Asgard · 10 Clown · 11 Sniper clone (`.hp=()`, `attackreach=` blank `:975-977`) · 12 Clone · 13
Robot ("needs parts") · 14 Race car (driver swaps in, piece hides; `.hp = 234`; `moveRange = 10 in one move + var
hacked` `:992-998`) · 15 CEO Hugotech · 16 Hacker · 17 Lawyer · 18 Mech · 19 Cacajao; unnumbered bat, fairy, "god
delusion", cat, dog `:1041-1051`; plus distinct **NIHILATOR** `:801-804`. Every slot carries the *identical placeholder*
`{st:32 hp:32 weight:40 soul:23 pow:23 int:66 loy:100 char:88 luck:23 money:100 beaut:77}` (first `:842`) — INFERRED: no
per-piece tuning was ever entered. Map071 confirms many as placed events (`Race car` EV3 note "up 2 10 moves%", `Mech`
EV2/EV4 "mv 4 (tank)", `Sniper clone` EV23, `clone` EV30-32, `Clown` EV27, `ATMAN SOL` EV58, `Lucky` EV73).

**Movement — what is coded.** **No chess vectors exist anywhere** (no knight/bishop/rook/diagonal/jump table in any key
file). Movement is a scalar range: `TsotsPeice.Moving = x < (rangeLim) || -(rangeLim)` / `y >== (rangeLim) ||
-(rangeLim)`, "rangeLim is peice move range"; exceeding it stops movement, offers end-turn/cancel `:245-250` (broken
pseudocode). Stated ranges: Map071 EV97 `rule database` — "each human unit may move 3 spaces per turn", "Merchant may
only move 1 square per turn", "Player gets 2 actions per turn"; by-name variants `clone #001 3 moves`, `Clown 3mv`,
`Sniper clone #001 3mvs`, `yogi das alami 1mv(HEAVY)`, `merchant fighter 1mv`, `sleeping mutant 4mv`; race car 10
(`Classical:998`), air ship "can move 10 spaces" (EV52; EV53 is named "20 mvs" but its note still says 10 — source
contradiction); commented sketch `checkmoveRange()` with `peicemoveRange = 4` (`Tsots Script calls.js:257-267`). Range
is deliberately hidden: "mysterious variable depending on how well u know ur peice, and how much energy it has… like
chess where moves aren't shown" (`Classical:161-164`). INFERRED: only x/y bounds named ⇒ orthogonal/square window, never
specified. Vision is separate: eyes set visibility (sniper/binoculars extend it) `:605-606`; night hides non-adjacent
pieces from player and AI `:233`. Armor weight limits range `:778-781`.

**Capture/combat/KO.** No chess capture; combat is a menu action `if attack { log as turn} attack = attackfun()` `:253`,
menus `[Move, Attack, Defend, <special>, Cancel]` (Map071 EV2 Mech adds `War Guns, Fly`; EV30 clone adds `Build, Assault
rifle`). `preempt()`: "%50 chance it attacks and negates enemy attack" when attacked adjacent, instead of defend
`:619-622`. KO: "a peice is ko'd if less that 10% health. cant move, but can be revived"; "under 0% health is dead…
heafty crime penalty" `:300-301`; killing a piece erases its crime (:1024-1025). **Capture is loyalty-based:** "If
loyalty below 1. U can capture peice" after "takes 3 loyalty from enemy" (Map071 EV58); clone at `loyalty < 30%` swaps
to clown (`Classical:983-987`). Killed Banker ⇒ "opponent takes all players money and items" (EV1 p.1; chat: "like a
check mate / if he has all ur cash" `Classical:746-748`).

**Turn/clock.** Chess clock: `stopWatch`/`setTime`/`selectTime()` → "initialize && start player one clock / player two
clock" `:542-553`; Map071 `End turn switch` EV12 ("start ur oppnents clock stop urs end ur turn", toggles switches
16/17) + `stop clock timer digit.` EV14/15/17. Budget: 2 actions/turn (EV97); `MOVES = 2 // 2 MOVE MINUMUM FOR COMBOS`
`:100-104`; `movesleft`, end-turn advances `:1275-1288`; rogue/clown acts once/turn free, +crime `:816-821`. Day/night:
"1 turn = 1 gamedayhour… 12 gamehour = 1 gameday" `:346-351` (conflicts with `Fastcount = "24 hours"` `:233`); tire "15%
faster at night", "sleep on bed 4 turns 2 restore energyVar" `:452-454`. `Defend last entirety of opponents turn`
(EV97).

**Win.** **No win check coded anywhere.** Hints only: EV97 truncated `KING / QUEEN / For a victory against oppent.`;
banker-death = total money/item seizure; `financial collapse` stub `:901-907`. INFERRED design: king/queen elimination
and/or economic elimination, unimplemented.

## 2. Story mode

`Tsots story mode.js` is a 20-beat linear outline (beats 2–20: `(UN)LUCKY`, `God Delusion`, `Down the rabbit hole`, `OUT
OF THIS WORLD`, `BRAND NEW SOUL`, `Perfect`, `Black Magic`, `Necromantic`, `Imagination`, `Pride`, `Red rock and roll`,
`Anime (TT)`, `SOlD OUT`, `FALLING`, `Glow in the dark nukes`, `Water works`, `The soul`, `Queen`, `King`) `:103-511`;
map 1: Lucky −75% downpayment, Edge −25% `:36-39`. **Halo Computer**: "stores army peices (as souls)… organization and
trade" `:17-18`; army "on CALL… will assemble for a fee", story fights use "just luky or lucky and gem and small team"
`:194-195`; fight-AI "controls movement, and spawning of Ai enemies… + lvlvar + difficulty" `:14`. Differences from
Classical: **height levels matter** (beat 4: above ⇒ can't be attacked/can't attack "unless on stairs… guns n spirit can
attack high and low… planes can hop right thru leveled tiles") `:149-152`; **HP scaling** ("hp goes up DRASTICALLY (but
still very low (glass cannon))" `:190`, mini-games raise health/spirit/stamina `:193`); **spirit skills earned via
inspiration XP** from talking/backstories/books/sketching (`:303-313`; techniques "God Delusion" beat 3, "black nothing
ball… soul draining… may fail" beat 8 `:236-239`); **sketchbook economy** (drawings log strokes; complex art =
flag/weapon generating "more money per turn", ~100 artworks, tradable/sellable/tax-yielding `:309-322`); capture by
trapping (beat 2 permachild soldiers `:116-119`; beat 17 free cacajaos vs water diplomacy `:445-448`). `Tstos Story mode
Peices.js` (38 lines, full read) adds only: "Luna - wife(queen) peice. can restore health thru luv and amp up lunar
clones" `:16` + assigned-online-code anti-hack note `:33-36`. Post-game: all fields unlock, AI pieces "instantly sets 2
way stronger… exponentially, till a max 9999999999999999999999 limit" `:482-485`; unlock Lucky by beating game, Sol by
"classic arena match at the super hi level" `:489-508`; own-AI training army gives XP `:508-509`.

## 3. Territory mode

**Comment-only; no runnable code** (`Territory_Mode` empty misspelled `intialize` `Territorymode.js:53-60`; broken
`Level_Editor` `:84-91`; invalid `$TileBild.prototype = function ();` `:180`). Fantasy: "BUILD YOUR TERRITORY!!! BUILD
YOUR EMPIRE!!!!" — live-in SimCity/dungeon-builder; run clones for soul; pit/trade/invade/tax other territories; "timed
game in the arena with the territory you made"; "up 2 8 ppl attached" online `:2-28`. **No tile-claim verb specified.**
Tiles built: `brick/steel/water`, "[tile restrictions: movement, accessibility; tile rewards:]" `:184-192`; walls
fence/earth/water/mountains/castle/smartwall/stairs/roof w/ durability, roads boost cars `:221-224`. Buildings:
barracks, courthouse, neighborhood (sleeps many), clone factory ("if clones < 50 produce.clone else produce.clone stock"
`:231-234`), farm (tended, cheap), training dummies, library (diplomacy+loyalty, no profit), store/superstore, factory
("ceo must remain in shop"), bank (interest/loans/tax; banker must stay or functions cease + disloyalty), shop (merchant
must be inside) `:130-159`. Army "up 2 22… depending map size 20/30/40" `:128`; upkeep is the loop: building drains
health/loyalty/hunger, clones die or clown-out, loyalty drains faster than board mode, dead⇒zombie (snipers only),
clowns can bankrupt you `:121,165-167,227`. `terRank` = piece level + bank + defense + yield `:94`; random AI
territories (10 layouts, hazards quicksand/lava/cliffs, guaranteed path) `:197-211`; base-raid win/lose transfers loot
`:200-205`; pet care (feed/clean/train XP/money) `:30`.

## 4. PrototypePiece (`PrototypePeice.js`, 1638 lines)

Only lines 1–41 are TSOTS-authored; rest is stock RMMV
(`Game_Message/Switches/Variables/SelfSwitches/Character/Player`). `TsotsPeice()` calls undefined `initialize` `:14-17`;
`engage()` only logs `:18-20`. Sole mechanic: `movecount = 0`, `peicemovelimit = 5 /// will tie into energy and hunger
var.` `:29-30`; overridden `executeMove` increments, logs "peicelimit" at ≥5, **moves anyway** (`break;` commented)
`:32-41`. Piece fields come from Classical, not this file: `isaPeice/canAct=true` `:28-32`; animate `1:plant 2:animal
3:human 4:spirit 5:undead` `:52-62`; machine `1:vehicle 2:robot 3:mech` `:79-87`; human `canmoveIndie/canAct/hasBrain`
(stress/hunger), `hasLyfebook=true` (inventory+wallet) `:65-76`. **No hp/mp fields here** (HP only in Classical stat
block; MP mentioned once negatively — highest-level skill "takes wait time, instead of mp" `Classical:707-709`). Stock
defaults if reused: `Game_Character.initMembers` `_waitCount=0` etc. `:438-446`; route codes 0–45 `:385-430`; A*
`searchLimit()=12` `:962-964`.

## 5. GAMEVARIABLES.js (158 lines)

Defines **no variable roster/constants**; overrides stock RMMV with debug logging. `setValue`: only `0 < id <
$dataSystem.variables.length`, numbers `Math.floor`ed (⇒ integer game vars, INFERRED), fires `onChange→requestRefresh`
`:2-26`. `operateValue`: constant-or-variable, negate unless op 0 `:30-34`. `command122` Control Variables:
Constant/Variable/**Random `min+randomInt(max-min+1)`**/GameData/**Script `eval`** over id range `:120-152`.
`command201` Transfer Player (direct or via variables) `:40-57`. `command285` Get Location Info
(terrain/event/tile-layers1-4/region → variable) `:63-95`. Only concrete assignment in corpus: variable **1 := 15**
(`Tsots Script calls.js:12-18`); Map071 EV129 `chimo var` ("corresponds with plugin Tsots Script calls.js", `\V[0001]`,
gate value 15) then command122 `[1,1,2,0,9]`. INFERRED (RMMV op2=subtract): 15−9. Map071 also uses switches 16/17
(clocks), 20 (EV1 page).

## 6. Script calls (`Tsots Script calls.js`, 268 lines)

Not registered plugin commands (`plugins.js` enables only stock TSOTSrpg_* + console). Vocabulary other maps invoke:

| Call | Meaning |
|---|---|
| `labia()` `:12` | "chimochio fairy initializer test": set variable 1 := 15, log player x/y + sum, return 15 |
| `carnival()` `:43` | Log player x, y, `newSum=newx+newy`; return sum |
| `mainstreet()` `:70` | Event #43 x/y → variables 8/9, return sum (unbalanced parens — won't parse) |
| `penis()` `:102` | Same with undefined index `n` (won't run) |
| `peiceChoices()` `:203` | Commented out: sketch menu `["Move","Lyfebook","Cancel"]` via `setChoices` + redefined `command102` |
| `checkmoveRange()` `:257` | Commented out: `peicemoveRange=4` vs `xpos+ypos`, set self-switch (uses `=`) |

Plus `GAMEVARIABLES.js` overrides `command122/201/285` (§5). Map071's real vocabulary is stock RMMV codes (655 comment
×1326, 401/402 text, 355 script — mostly notes, 101/102 menus, 123 self-switch, 121 switch, 122 variable).

## 7. Trade, skills/spells, evolution, economy, multiplayer, timers

**Trade/economy.** "NEGOTIATION MENU" (money/stock/loans/billing) = trade with own/enemy merchant, pay pieces, automate
payments (robot factory) `Classical:397-403`. EV97: pieces hold own money/items, pay for own buys; dead CEO ⇒ money to
CEO-or-hacker. Banker EV1: `Get Loan/Repay/Invest/Loan to opponent`, "Pays 15,000 tax. Holds all your items."; deposits
earn interest by level, can go negative (bank failure), less held = less secure `Classical:741-754`. Merchant EV51: "if
merchant is dead, u cannot initiate buy or sell". AI finance: "buy low || sell high. get loan" `:492`; restock pulled
from "chimochio supply", shipment "in one-3 turns", bank buys cheaper as you sell more `:1132-1138`; "supply of gasoline
per turn… adjusts stock market prices" `:1168-1169`. Item slots 0 Money…4 blood (no sleep, weaker daylight), 5 building,
6 electrical materials, 7 Computer/Lyfebook, 8 Aibot `:1082-1251`. **Crime:** per-piece, uncapped ("rising 2 like
300000… hp at 100"), lawyers seize all, repeat offenses escalate, self-defense adds none `:824-827,1024-1031`.

**Skills = jobs/methods with levels** (slots limited; level by teaching/practice; "level 50 chefs can name their own
dishes" cheaper/consistent `Classical:673-692`): teacher, chef, builder, engineer, diplomat, warrior (bone-breaks,
dojo), soldier (sniper/mines/bleeding), hacker, tear-it (spirit art), healer, assembler, banker/bookie, lawyer→judge
(fines scale, chain lawyers) `:696-773`. Cost = wait turns not MP (§4); user-rearrangeable menus `:577-588`; rare
level-down `:787`. **Spells (only numeric table: Map071 EV58 Sol):** Soul-blast 2 dmg/10 spaces/1 soul; Fire 3/5/2;
Spirit blast 5/2/3; Nothing blast 10/3/must-charge; sword 5 dmg/1 soul/+10 crime; defend 50% evade else half; diplomacy
−3 enemy/+2 friendly loyalty. EV26 spiritual practice: charge +1 soul; revive opponent 5 soul (+with 5 soul); zombie
revive 1 soul; nun precautions free; nun buries next to Lucky ⇒ +1 soul. EV21 `sol blast` note "-1 sol". **Evolution:**
vampire bat 1 dmg, "10% chance… evolves into… demonpyre" (EV19); fairy "10% chance evolves into soul demon faerie… Gains
+1 hp for attacking" (EV61); clown "/10 can summon rainbow dash" (EV27); clone→clown loyalty<30%; Alpha Sinder
clown→soldier 1 turn (EV42); seeds→tree 5 turns (EV67).

**Multiplayer/timers.** Local: 1P vs AI / 2P hot-seat / AI-vs-AI (§1). Online only in supplementary
`SpiritPeaces]👻️♟️/`: per-player time bar, skipped on timeout, "15second per turn 30 second turns" (`Tsots Online
mode.js`); spirit pieces act at "THE GLOBAL HOUR TURN" after all act (`TsotsGAMEMANAGERglobal.js`); lobby round-robin
(`TSOTSlobbys .js`). Timers: chess clocks (§1), limit 1min–∞ `:21`, 1 turn=1 hour `:346-351`, job waits (early/late,
cancel scraps) `:707-709`, resupply 1–3 turns `:1134`, mutant "wakes 10 turns" (EV49). `TsotsPhysicallite.js` = 6
comment lines: stripped Classical, "no smart computers", physical-retail model. `main.js` stock 9-line boot. Crime/legal
is pervasive economy (§ above).

## Proposals for Chimochio ops (lead/owner decisions — no edits made)

**Confirm if matching:** per-piece move integers (3 default, 1 merchant-type, 10 vehicle/airship), 2 actions/turn,
defend through enemy turn, chess clock started/stopped on end-turn; KO at <10% HP (revivable) vs death ≤0% + crime;
capture/conversion by loyalty (capture ≤1, clown <30%), not HP-zero; skills costing wait-turns not MP, levelled by
teaching/practice; per-piece wallet+inventory with merchant/banker as gated trade/loan endpoints (dead merchant⇒no
trade; dead banker⇒winner takes all); soul as spendable for spirit attacks/revives per EV58 table.

**Would change current ops if adopted:** win rule must be invented (king/queen and/or banker-death implied, never coded
— label ours as such); movement shape (hidden scalar rangeLim square, no vectors/diagonals/jumps specified —
chess-vector `move` would be our addition); day/night (1 turn=1 hour, 12h vs 24h conflict, night 15% tiredness + hiding
— numbers to decide); story-only systems (height gates physical attacks, inspiration-XP spirit skills, sketchbook
money/turn, post-game exponential scaling) better as separate ops; evolution hooks (10% per-move rolls, loyalty
conversions) suggest a transform/`monster` op keyed on loyalty+rolls that plain capture misses.
