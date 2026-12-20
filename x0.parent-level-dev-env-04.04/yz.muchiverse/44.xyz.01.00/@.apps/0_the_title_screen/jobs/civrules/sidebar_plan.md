# Civ-planet: sidebars (jump + state, right-hand menus), art, and what comes next (plan, 2026-12-20)

Owner words, 2026-12-20: "all the planets esp civ game should reuse the jump sidebar for whatever entities / states in game"; "when jumped to we could also show either href or new sidebar with state options, unless those are shown in another menu"; "in right sidebar we can show things like trade/diplomacy menu etc or whatever, especially those things used in later civs, at least write up in plan"; art "voxels or even extruded emojis as we use for sprites is fine".
Labels: BUILT (ran, evidence), DESIGN (not built).

## 1. Art (BUILT 2026-12-20)
- The engine extrudes any event row whose name has a picture `shared/brixels/<name>-front.txt` (32 columns, 20..29 rows, letter palette). Proof photo: a character stands upright on the globe (XO 5.earth-populate-proof additions pending).
- 9 free-worker drawn sprites (debil, mac, jb; judge `jobs/civart/judge.sh`, fails on a stub) x 2 civs: settler, warrior, phalanx, legion, city_small, city_mid, city_large, apollo, wall. civ 2 is civ 1 with J recoloured to R. I read every picture; quality: settler/warrior/phalanx/small+mid city good; legion weak; large city, apollo and wall need a second pass (DESIGN).
- `civ_planet_op events` names the sprite by unit kind and city size (1-2 small, 3-5 mid, 6+ large); harness case `civ_planet` checks the mapping and that all 18 files exist.
- Open: walk animation (2-3 frames), a "city founded" pop, improvements (road, farm, mine), fog and borders, fortified and veteran marks, more civ colours (3 and 4).

## 2. Left sidebar: the jump bar for every planet (DESIGN; the Earth version is BUILT)
- Built for Earth moth: one `> place` button per `places.pdl` row, search field, two-click jump through `earth_moth_op goto` (cursor + camera + delayed re-assert).
- Generalise: (a) a `goto_cell x y` verb beside the lat/lon one; (b) the bar rows come from a small data file or a derived list, not C per game; (c) civ-planet rows are DERIVED from the ledger (`civ_op units`, `cities`): one button per city, per unit, "next unit" first, capitals, filters `mine`/`rival` in the search box. Nothing is stored: delete and regenerate.
- Same behaviour on every planet page (metal sun, Earth, civ-planet): the bar follows the page's own `stamps` data.

## 3. State mode after a jump (DESIGN)
- Two clicks on a city or unit: the camera jumps and the left bar swaps to STATE mode for that thing, with a "back to list" button. Buttons come from `civ_op <ledger> legal <id>` (what this unit or city can do now): unit = move, found city (only when legal), fortify, skip, next unit; city = build list with costs, size, stock.
- Every button runs an op that appends ONE ledger row (the ledger stays the only authority, no ghost data). Check first how the civ-snes 2D menu and `keys.pdl` / `verbs.pdl` are wired in the editor and reuse them; build no second menu.
- An `href` row at the bottom (tutorial text, rule explanation) is cheap because `text.pdl` is data.

## 4. Right sidebar: the game's wider menus (DESIGN)
The right bar carries panels about the WORLD and the RELATIONS, not the selected thing. Each panel is a data page of buttons plus read-only lines, each button one verb, each line derived from the ledger.
First set (the civ-snes rules exist for most of these):
1. Status: turn, gold, tax/lux/sci rates (`rates` verb), research (`research` verb), score.
2. Tech: known techs, what is being researched, what each unlocks (`tech.pdl`).
3. Cities list and units list (sortable by size, by status), the same rows as the left jump bar but with numbers.
4. Wonders and victory: Apollo program progress, spaceship parts (`apollo`, `structure`, `component`, `module` kinds already exist), conquest status.
Later-civ panels (the owner's "things used in later civs"; each needs its rules as ops first, D92, with RULE rows and a harness case; none exist yet):
5. Diplomacy: contact, treaties (peace, alliance, shared vision), embassy, war declaration with senate rules, demands and tribute. Ledger rows `TREATY|a|b|kind|turn`.
6. Trade: caravans and trade routes between cities, resource trading between civs, a simple market (buy and sell for gold). Rows `ROUTE|`, `TRADE|`.
7. Government and policy: government type with its modifiers, laws, unrest, martial law.
8. Espionage and sabotage: spies, incite, sabotage (rules first).
9. Religion and culture: culture score per city, borders and their growth.
10. Economy detail: budget by city, upkeep, buildings, happiness and pollution.
11. Advisors and the event log: a scrollable log of what happened this turn (derived from the new ledger rows), advice lines from `text.pdl`.
12. Players: all civs, their relation to you, their score, who is a human and who an agent (the SEAT rows).
Rules: no panel ships without its verbs as ops with RULE rows and a harness case; text and tutorial live in data; stakes are tears and cones only.

## 5. Build order (each step ends in a photo or a harness case)
1. Wire sprite events into the per-turn film loop (`civ_turns_op` + `civ_planet_op events`); photograph turns 1, 5, 10, 16 close up.
2. `goto_cell` + the jump bar on civ-planet from the ledger; photograph a two-click jump to a city.
3. State mode from `legal`; harness case that each button's act appends the right row.
4. Right bar panels 1-4 (data only, existing rules), then 5-6 (rules first).
5. Walk animation, improvements art, a second pass on the weak sprites (free workers on all three machines).
6. The narrated video (EN voice + JA subs, Kokoro on debil, real photos only).
