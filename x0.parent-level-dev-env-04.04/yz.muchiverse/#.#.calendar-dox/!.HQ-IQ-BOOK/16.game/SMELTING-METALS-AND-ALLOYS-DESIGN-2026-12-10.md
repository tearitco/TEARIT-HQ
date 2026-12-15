# Smelting, metals and alloys in rmmc (design and status, 2026-12-10, decision D242)

Owner 2026-12-10: "add the smelting and different metal types ... and have a similar concept bank / weights to our chemistry recipes". Today the torch needs only mined coal and a stick (D239); there is no furnace; the vehicle parts (D210) use STAND-INS ("iron comes from stone and charcoal, no mine for iron"). This design replaces the stand-ins with real processes.

## 1. What the chemistry domain already has (the pattern to copy)
- Ground truth: `&.widgits/concept-bank/data/chem/elements.pdl` (118 elements, hash-locked; `mass_number` is an integer approximation).
- Deterministic checking, no model: `ops/chem_label.c` parses a formula against the element table and writes `FEEDBACK` rows (`concept=chem_formula`, `valence=+1|-1`, `layer=curriculum`).
- Weights: `FEEDBACK` rows feed the concept weights (tutorial doc 17 and 18, the weight formula); a model only DESCRIBES. Image words: `data/img/words.pdl` `WORD | id | text | kind | weight`.

## 2. What smelting copies
Data `@.apps/rmmc/smelting.pdl` (METAL, FUEL, REACTION, REACTION_OF, ALLOY, STEEL rows); op `@.apps/rmmc/ops/smelt_op.c`:
- `check`: every symbol is a real element; every REACTION balances PER ELEMENT (conservation of mass); alloy percentages sum to 100. A harness fixture with an unbalanced reaction, a fake element `Xx` and a 99 percent alloy must FAIL.
- `table`: which fuel can smelt which metal (fuel `max_c` >= metal `smelt_c`): tin and lead with wood; copper and iron need charcoal or coal. Derived, not typed. Ore items per ingot are derived from the reaction (iron 1, copper 1, tin 2, lead 2).
- `gen`: the PROJECTION `smelting.gen.pdl` of RECIPE rows for `vox_op` (station `furnace`): 10 smelting recipes plus bronze (14 copper ingots and 1 tin ingot make 15 bronze: the integer mix closest to 12 percent tin by mass).
- `iron_class <percent carbon>`: wrought iron, steel (0.2 to 2.1 percent, inclusive), cast iron.
- `feedback`: `FEEDBACK` rows `concept=smelt_balance` and `smelt_alloy_sum` in the chemistry shape.
Real processes named in the data: carbothermic reduction (hematite, cuprite, cassiterite, litharge with carbon), pyrolysis of cellulose (wood to charcoal; the fire rules already burn wood to charcoal), bronze = copper with about 12 percent tin.
GAME CONVENTIONS (said in the data): `smelt_c` is ONE simplified reduction temperature per metal (real melting points are in `melt_c`); fuel `max_c` values are assumed round numbers; an ingot stands for 2 atoms; lead ore is litharge (galena needs roasting, not modelled).

## 3. Design-choice test (D242)
1. One authority per fact: metals, fuels and reactions live in `smelting.pdl`; the RECIPE rows are a PROJECTION (`gen`), never hand-edited; elements stay in the locked table.
2. Modular: a pure op over data, no engine change; the game sees ordinary RECIPE and BLOCK rows.
3. Scalable: the tenth metal is one METAL row, its reaction and one REACTION_OF row; `check` proves it balances; no C.
4. Long term: the same FEEDBACK rows feed the concept weights and the exams (a smelting exam can be generated like `chem_exam`); the same words feed image prompts.
5. House shapes: pdl data, a pure op, a harness case that can fail (case `smelt`), every rule an op (D92).

## 4. Status 2026-12-10 (what is built, what is NOT)
- BUILT: `smelting.pdl`, `ops/smelt_op.c` (check, table, gen, iron_class, feedback; installed), the case `smelt` (33 pass; the judge, written FIRST) with fixtures `smelting_bad.pdl` and `smelting_empty.pdl`. A build without the balance check stops finding the unbalanced reaction (the negative control).
- ALSO BUILT (D242 steps 2 and 3, 2026-12-10): smelting recipes in the game (`vox_op` reads `smelting.gen.pdl`; case `rmmc_smelting` 31), ore blocks (iron, copper, tin) with tiles 29 to 31 made by `rmmc_tex_op retint` (case `rmmc_tex` 14), the furnace block (drawn with the brick tile by ALIAS), COLOR and WORDWEIGHT rows, and `smelt_op words` (16 candidate image-word edits in the img_edit format, validated by the real `img_edit validate`; the file is `&.widgits/concept-bank/data/img/candidates/smelting-1.cand`, NOT promoted: a person runs `img_edit promote`). The hex colours are ASSUMED from standard references: the repo has colours only for compounds.
- STILL NOT BUILT: lead ore (no free atlas tile: all 32 slots are used), a furnace tile of its own, ore placement in the mountains (`rmmc_ore_op` places only coal), ingot icons, the earlier-listed items marked below. Old list: the `furnace` block and its tile; ore BLOCK rows and placement for iron, copper, tin and lead (extend `rmmc_ore_op`, depth by metal); the metal ingot items and their sprites; `vox_op` recipe table cap (32, now 23 used; raise to 64); recipes that USE ingots (iron pick, the D210 vehicle parts replacing the stand-ins); a harness case driving the real verbs (mine ore, craft a furnace, smelt, craft a tool); concept-bank words for the new items; a film; carburisation (steel as an actual recipe: one charcoal per iron ingot would give cast iron, which is the real chemistry).
