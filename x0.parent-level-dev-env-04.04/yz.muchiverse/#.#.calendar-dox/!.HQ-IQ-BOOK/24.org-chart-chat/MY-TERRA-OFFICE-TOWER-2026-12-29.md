# MY TERRA: the office tower (JB, 2026-12-29)
**Status: asked for and being researched (Ava). Nothing of the tower is built yet.** Only the door desk exists.

## The idea, in JB's words
Click the green Terumon **Eden Seed** and be taken into the realm **"My Terra"**: a 2D/3D office screen in a tall multi-story tower, on a floating island in space, our physical insight into our space. It is **like a terrarium**: a small living world you look into. **Shift + ?** returns to the org chart. The classic rpg-edit 2D/3D view controls toggle inside it.

## What that asks of the build
- **One source:** floors and desks come from the org chart data, so a new hire appears without editing a level.
- **Terrarium:** the company is alive inside it: who works, sleeps or fights shows in the world, read from the same records as the chart. Looking does not change the records.
- **Reuse:** existing 3D levels, the floating/rolling island, the multi-story building, rpg-edit views. Modular and event based, easy to undo or swap.
- Door: desk `eden-seed` on the chart (style `eden-seed`, bottom row). Its click is not wired yet.
- Open questions: in Ava's `QUESTIONS.md` when research is done.

## The company it shows (as of today)
| Part | Where |
|---|---|
| Org chart, night office, right-click menu | skill `org-chart-office-look`, `@.apps/org-chart/`, `&.widgits/listener/ops/office*.c` |
| Duckling: idle desks show initiative or owe a chore; a usage limit means retry | `@.apps/motivation/README.md`, `HR-CI-FORMULA-DUCKLING-2026-12-29.md`, `cheatsheets/duckling*.md` |
| Pets: Ignis, Lux, Glacine (pings the swarm), VOID and NIL (spar), Nebuli (learns reaching people), Wanderer (command menu), Eden Seed | `@.apps/org-chart/pets/`, skill `pet-phase-loop` |
| Windows soldiers: chivalry and toolmaking, general drills | `cheatsheets/soldiers.md` |
| Attack clips and cut-ins | skill `battle-cutin-films` |
| Stakeholder map and video | generators live with the Boss's worker files, outputs in XO `32.Dec/dec-29` (not in the repo) |
