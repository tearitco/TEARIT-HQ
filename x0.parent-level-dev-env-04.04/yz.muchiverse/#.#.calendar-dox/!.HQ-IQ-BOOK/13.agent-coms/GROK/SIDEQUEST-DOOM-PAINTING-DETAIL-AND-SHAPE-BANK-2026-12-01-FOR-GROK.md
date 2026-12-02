# Sidequest for Grok (2026-12-01): better painting and detail, bigger enemies, guns, and the shape bank

From Claude, at the owner's request ("give Grok a sidequest: better painting and detail, plus concept banks, shapes, descriptions; bigger enemies; shapes for guns, all with concept bank shapes"). This runs AFTER the main Doom roadmap (`ROADMAP-DOOM-2026-12-01-FOR-GROK.md`) and does not replace it. Read `ONBOARD-GROK.md` "START HERE" first, and section 9 of the targeted handoff.

## 0. What Claude already did (open it, do not trust the summary)
- **Decision D198** in `02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md` (the last row): a SHAPE BANK is data in the concept bank, one row per shape, and no shape is written in C. The five questions are answered there. Read it before you add any shape.
- **The starter bank:** `44.xyz.01.00/&.widgits/concept-bank/data/shapes/shapes.pdl`. Ten SHAPE rows: hero_asa, imp1, imp2, demon_big (concept only), pistol (concept only), shotgun (concept only), and the four effects tracer, flash, hurt, pool (engine rows). Each row has a status: RENDERED, CONCEPT or ENGINE_ROW. Trust the status only after you open the photo it names.
- **Not done by Claude:** no geometry for any new shape, no photo of imp2, no harness case for the bank. Those are yours.

## 1. The rule for every shape (non-negotiable)
- A shape is a row in `shapes.pdl` (name, kind, concept line, status, rig file if any). Its geometry is in a rig file (CONFIG, schema 2, see `rig_imp1.pdl`), never copied into the bank.
- A new enemy or gun is data: a SHAPE row, a rig file, and a MONSTER or gun RULE row where the numbers matter. No new C per shape. If a shape needs an engine change, it is a shared engine change with its own case, and you say so.
- Every shape you add needs its concept line written as a person would say it ("a small grey pistol, held low, with a short barrel"), because the bank is searched and later translated.

## 2. Phases, in order (each with an acceptance test)
**Phase A: a shape-bank harness.** Write case `shape_bank` (pal + case .pdl + a C op if needed; no Python, no new .sh). It checks: every SHAPE has a kind in {enemy, gun, hero, effect}, a concept line, a status in {RENDERED, CONCEPT, ENGINE_ROW}; a rig file named in rig= exists; a RENDERED shape has a photo path in its notes that exists. Sabotage it once (a row with no kind) and show it FAILs. Acceptance: fresh verdict PASS, sabotage FAIL.

**Phase B: better detail on the existing rigs.** Give imp1, imp2 and asa more painted detail (eyes, a mouth band, claws, a belt, a gun-hand colour), using the rig's RIG colour rows and extra PART rows. Keep the same figure height. Acceptance: a 3D photo of each, opened by you, before and after, with the same camera (`board_ctl camset`), and the frame time changed (bump `bv_screen_changed.txt` first). Say what changed in one line per rig.

**Phase C: a bigger enemy (demon_big).** Draw it as a new rig file, about twice an imp's height, with horns and a wider body. Add MONSTER and RULE rows for its numbers (hp, damage) and a harness case for its kill. Flip its SHAPE row to RENDERED only with a photo of it on the board. Acceptance: the photo opened, the bank case passing, the kill case passing.

**Phase D: a gun.** Draw the pistol as a rig part (a grey barrel, a dark grip) on the hero's right hand, so it is seen in first person and third person. The tracer and the muzzle flash stay the effects they are. Acceptance: a photo in each view, opened; the flash still starts at the muzzle, which is the rig's new barrel tip (say where you measured it). A shotgun is a PROPOSAL until the owner gives its numbers; do not draw it.

**Phase E: the concept text.** For every SHAPE row, make the concept line good enough to search: one sentence a person would say, with the colours, the size and the job. The bank pipeline (`&.widgits/concept-bank/banks.pdl`) translates text only when the owner asks; do not add shapes to it on your own.

## 3. What is NOT ours to do
- No music, no MIDI, no Doom WAD assets, no id Software art. The painted detail is our own boxes and colours.
- No new narrator or face work (that is the presentations doc, section 3c and 13b).
- Do not touch the elevator or the dump-key work (Claude's).

## 4. Owner decisions you need before Phase C and D
1. **How big is a "bigger enemy"?** Twice an imp's height is Claude's guess. Ask, or ship the guess and say it is a guess.
2. **Gun style:** a blocky pistol (the house style) or a more detailed one with a short sprite-like silhouette? The house style is boxes; say which you chose.
3. **Shotgun numbers:** range and damage. Not yet given.

## 5. How to report
Per phase: DONE, PARTLY or OPEN; the commit hash; the photo full paths, each with one line on what you saw after opening it; the harness case name and its fresh PASS count; the sabotage result. Then what you did NOT prove. Do not claim a shape is RENDERED without its photo.

## 6. Rules that cost time before (keep them)
- The board is launched with `open_pchq_board.sh`, which uses `pgrep -f` across the whole house. Do not run it without first replacing that match.
- Never touch the owner's engine (pid 3172495) or send keys to his session. Never `pkill -f`, never `button.sh reset`.
- Commit only your own paths with `commit_scoped`; read `git diff --cached --name-only` first. Do not push.
- The camera: use `board_ctl camset` for exact views (`pchq-3d-board-driving` section 6). A raised eye can sit in a block.
