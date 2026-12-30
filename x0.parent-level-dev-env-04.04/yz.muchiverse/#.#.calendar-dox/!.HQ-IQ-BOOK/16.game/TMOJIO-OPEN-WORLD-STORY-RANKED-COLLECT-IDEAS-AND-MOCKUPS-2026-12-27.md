# Tmojio and the open world: ideas, mock-ups, status (2026-12-27)

Companion to `TMOJIO-DESIGN-KID-FRIENDLY-ANIMATED-TEAR-IT-GAME-ON-THE-CHIMOCHIO-OPS-2026-12-27.md`. The clickable version is `tmojio.html` (public tab beside the Chimochio viewer: https://tearitco.github.io/tearit-web/tmojio.html, and a copy in `44.xyz.01.00/&.hq-apps/tearit-web/docs/tmojio.html`). Labels: **BUILT** (exists, was run), **MOCK-UP** (a browser toy, not the game), **DESIGN** (planned), **IDEA**.

## The ideas, as the owner stated them (2026-12-27)
| # | Idea | Where it shows in the page | Status |
|---|---|---|---|
| 1 | Open-world wandering MMO trader area, RuneScape-like | World tab (clickable towns, party trails the hero) | MOCK-UP |
| 2 | Quest board, missions, WoW-like raids | Quests, Raid tabs | MOCK-UP |
| 3 | Level ups and grinding like a roguelike, but with Dwarf-Fortress depth | Grind (runs, perks, nap instead of defeat), Colony (jobs, food, stalls) | MOCK-UP |
| 4 | Use the Chimochio notes in 2D for now, 3D optional | whole page is flat boards; the meadow page already runs in rpg-edit | meadow page BUILT |
| 5 | Plants-vs-Zombies and Candy-Crush feel | Mini tab: lane guard, match-three | MOCK-UP |
| 6 | Story mode: levels, exploring the open world, missions, stores | Story tab (chapters open by hero level, a store, clear for XP) | MOCK-UP |
| 7 | Capture Tmojis in the wild, use them in online PvP and raids | Collect tab (explore, net, rarity); the first four of the party fight on the ranked board and fill the raid | MOCK-UP |
| 8 | Trade Tmojis | Collect tab, trade with a buddy (accepted if what you give is worth the same or more; no money in kid mode) | MOCK-UP |
| 9 | Deposit like a storage PC, walk around followed by a party of 10 (6 for now) | Party and Box; Party size is a rule 1 to 10, default 6 | MOCK-UP |
| 10 | Meta-editable like Teario and level makers | Maker tab: paint the 7 by 7 board, edit rules as data rows, edit quests as JSON, press Play this level; same text format as the real map file | MOCK-UP |
| 11 | Save, load, easy controls | HUD Save, Load, Export, Import (browser storage and a copyable code); keys: 1 to 9 tabs, [ ] prev/next, on the board Tab, arrows, Space, Enter | MOCK-UP |
| 12 | Chess.com-style ranked play: Elo, timers, like the Chimochio house rules | Ranked tab: time controls 1 min, 3+2, 5+3; a buddy to play (Sunny 1000, Zippy 1200, Cleo 1400); Elo `Ea = 1/(1+10^((Rb-Ra)/400))`, start 1200, K 32; losing on time; kid medals that never go down | MOCK-UP |

Name check (owner, 2026-12-27): these creatures are **Tmojis**, not terumon (terumon is the house's other species).

## How it maps to the house (READ, nothing here was run for the mock-ups)
- Elo and clocks copy the rules in `@.apps/chimochio/ops/chim_ladder_op.c` (start 1200, K 32, derived from finished ledgers) and `chim_clock_op.c` (bank plus increment per completed turn, flagged at 0). Those ops are written, not yet run in this house.
- The buddy is a toy version of what `brain_op` does (weighted personalities, ties broken by a seeded hash; harness case `brain` 19 pass 0 fail).
- Capture, Box, party and trade need new ledger rows and rule ops (one rule = one op, D92); today none exist for Tmojio.
- Meta-editable fits the house shape already: a board is a folder of data (`map.txt`, `cells.txt`, `events.txt`), rules are RULE rows, the editor is rpg-edit; the Maker mock-up is that idea in a browser.

## What is real today
- BUILT: the Tmojio book in rpg-edit (`book:Tmojio page:meadow`), seen on screen 2026-12-27: grass, four hedge squares, three gates. Case `tmojio_board` 11 pass 0 fail. The eight Tmojis are read by the engine (`events_read=8`) but are not drawn in the flat view yet.
- The page was tested in headless Chrome by script: 25 checks passed (Elo 1216 / 1184 / 1224, losing on time, save and load round trip, a hostile save code is cleaned, Box and party rules, trade accept and refuse, Maker import, quests JSON, keys, chapter locks). Not tried: a phone, other browsers, a human playing it.

## Order to build the real thing (proposal)
1. Draw the eight Tmojis on the meadow (2D). 2. Hearts, boop, nap, stars as rule ops with cases (S-T2). 3. Play a buddy through `brain_op`. 4. Ledger rows for capture, party, Box, trade. 5. Quest ledger and one town. 6. Ranked games through the ladder and clock ops. 7. Story chapters, then raid room and run pages. 8. Online play last, after a safety and privacy review for children.

## Open questions
Which creatures wear Flame, Leaf, Splash and Helper; one big map or linked boards; whether raids need other people or AI friends can fill the party; whether a run's defeat stays a nap for everyone; the party-size rule (6 now, up to 10).

## Publishing note
The public copy has no private paths, no story names and no quotes from the owner's notes (scanned: 0 hits). It was committed to the public repo as `tearit-co` (commit `30f1233` in `tearitco/tearit-web`) after the owner's explicit go-ahead on 2026-12-27. Mock-ups are labelled as such on the page.

## Added 2026-12-28, spoken by the owner while playing (heard through the microphone, so the wording is the machine's; nothing below is built)
1. **Weapons, power-ups and level-ups** for the same monsters.
2. **Make your own games and matches:** copy the RPG editor's interface, with your own maps, teams and data. (Proposal: stay in rpg-edit, where Tmojio already runs as a book, not a second editor.)
3. **Story mode and PvP mode.**
4. **Shops:** the player is the MANAGER of the monsters, walks around between shops and buys things for them; or the monsters buy for themselves, from the shops or from each other, as they want to.
Proposed order: level-ups, items (weapons, power-ups), coins and shops, match editor, story, PvP. Shops need items and coins first. For reuse, READ before building: `chim_market_op.c`, `chim_brain`/`chim_ai*_op.c`, `chim_ladder_op.c` in `@.apps/chimochio/ops`, `_shared-lib/khtpm_inventory.c`, the editor's coin shop.
Answered by the owner the same day (spoken): coins come from winning matches; monsters pick up items, enemies drop items; they get experience; they learn skills particular to their own race or class; they learn magic.
And: monsters decide for themselves and rarely ask the player; the player can step in at any time they want.

## The goal behind it (spoken by the owner, 2026-12-28)
A voice-controlled game platform: the player has the same experience the owner has now (talk to a boss who runs workers), but with their own monster army; the monsters are trained or fed whenever they need it by local AI made in-house through attrition; it teaches people who do not code how to manage agents.
In-house today: hearing (whisper tiny.en on the Mac, local fallback), speaking (Kokoro on the Mac, local fallback), the buddy's play (rules + scoring in `tmojio.c`, no model). Outside today: the thinking of the boss and the worker (Claude). On the Mac, unused for this: Ollama with small models (gemma3:270m, gemma3:1b, qwen2.5-coder and others).
Proposed steps, each with a case that can fail: V1 a fixed command grammar ("leaf, go up two", "boop the skeleton") from the heard text to `tmojio_ctl` commands, no model; V2 every heard phrase and the command it became is kept as a row (the training data attrition needs); V3 a small local model only for phrases the grammar does not know, answering in the same fixed line, the rules still refuse what is illegal; V4 each monster keeps its own learned weights. The outside model stays a teacher and must graduate away.
