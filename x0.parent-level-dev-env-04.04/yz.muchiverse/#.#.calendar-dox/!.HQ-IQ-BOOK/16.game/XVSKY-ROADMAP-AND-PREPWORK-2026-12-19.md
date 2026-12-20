> Drafted by a free worker (job xvsky_md, machine debil, model subq-savant-1.4-free, structural judge accepted); read in full by Claude Sonnet 5.5.
> **Updates 2026-12-19 after the worker (observed):** debil is back online (ssh accepted); jb works as a worker machine; the Death Star plan now loads (pdl_model_split_op, 52 and 44 shapes); a one-call page tool page_from_model_op exists; pages metalsun_alpha and metalsun_beta are in the earth-moth book (flat; not yet seen in the editor); the cap-or-whole-planet question (P0) is still the blocking owner decision.

# XVSKY Roadmap and Prep Work

Status: draft for owner review, 2026-12-20.
Scope: built only from the files in this folder.

**How to read the labels.** Every factual statement carries one of three tags:
- **READ(file)** — taken from that file in this folder.
- **OWNER** — taken from `owner_answers.txt`.
- **OPEN** — not stated in any file, or explicitly not yet decided.

Anything that is a *proposal* (a plan I am suggesting, not a fact) is marked **proposal (OPEN)**. I do not invent names or numbers: where a value is missing I say OPEN instead of filling it in.

---

## 1. Goal and what the owner will see first

The real goal is to **see buildings and entities on earth-alpha / earth-beta when zoomed in**, and this has not been seen yet [OWNER]. Alpha and beta are the same planet; beta is the control [OWNER]. Two scale profiles exist for two play styles: **realistic** (small things, the planet feels big) and **big** (larger entities, the planet feels small). Alpha is realistic, beta is big [OWNER].

The owner asked for **proof first**: an mp4 of driving a jet or ship around the planet to see them, plus a **test page that shows a diff of scale choices** [OWNER]. So the first thing the owner should see is:

1. A single test page with the realistic and big profiles side by side, on the same planet and the same marker set (proposal (OPEN): the page does not exist yet).
2. The jet-flight mp4 captured from that page (proposal (OPEN): capture tooling does not exist in any file).
3. A short owner presentation built from those two artefacts. Presentations go to the owner first and stakeholders later, and coding comes before polished presentations [OWNER].

After Earth, the plan is to show planets populated: Earth first (round, populated), then Moon and Mars, with placed things plus a basic simulation to show dynamism; car traffic comes later [OWNER]. Venus is also simulated, as "flytrap phonk", and the Death Star lives near Venus [OWNER].

---

## 2. Where we are (observed state)

- **Nothing is drawn on a globe except the walker body** (a particle). `planet alpha` and `planet beta` have no `geom3d.txt` and only 4 `block` rows in `events.txt`. So "no buildings when zoomed in" is expected, not a bug [READ(globe_design_read.md)].
- A globe page is a **200x200 cell map drawn as one smooth sphere**; earth radius is **92 world units** [READ(globe_design_read.md)].
- The 200x200 page is an **orthographic disk on the upper cap**, not a full-planet map: the shader clamps `ivec2(floor(gp.xz - gc.xz + gc.xz + vec2(0.5)))`, which reduces to flat world x/z indexing [READ(globe_design_read.md)]. A whole round Earth would need a second mapping (two caps or a cube/equirect lookup) [READ(globe_design_read.md)].
- The walker formula is already proven: `n = (dx/R, sqrt(R*R - d*d)/R, dz/R)` with `R = 92` [READ(globe_design_read.md)].
- **Nothing below was built or seen on screen** [READ(globe_design_read.md)].
- The project is a **hybrid**, not fully procedural: a curated 15-node spine plus procedural fill only inside Andromeda and the hydroverse [READ(spandro_notes.txt)].
- The game spec's prototype scope is 1 system, 3-5 planets, 1 faction, 1 settlement, with the policy "generate broadly, simulate selectively, curate key destinations" [READ(xvsky_game_spec.txt)].
- The last worker run on record is `globe_pop` on machine **mac** with model `opencode/hy4-flash-free`; the first model returned nothing and **debil was refused by a changed SSH host key** [READ(globe_design_read.md)].

---

## 3. Architecture: the muchiverse book holds universes, the curated spine and the generated planets

The design has three layers, and they must not be mixed:

1. **The muchiverse book.** The new rpg-edit book **"xvsky" holds UNIVERSES** (a "muchiverse"), not planets [OWNER]. Soul Pen and Bible locations go inside the muchiverse for now and can also stand alone in a "museum" [OWNER]. The lore is Creative Commons [OWNER].
2. **The curated spine.** The 15 hand-authored nodes (Earth ... Ark Horizon) are stored as ledger rows with fixed ids [READ(spandro_notes.txt)]. The first data format is a node graph: `NODE | id | name | kind | region` and `PATH | from | to | type`, covering main/side/secret paths, portals and save points [READ(spandro_notes.txt)].
3. **The generated planets.** Seeded planets exist **only inside Andromeda and the hydroverse** [READ(spandro_notes.txt)]. Generated planets are identical for everyone from the seed because the generator is integer-only [OWNER], and planet types reuse the concept banks [OWNER].

Supporting rules already stated:
- **Centroid** is both a university and cities on asteroids [OWNER]. An earlier note flags the tension that Centroid is a middle asteroid in the notes but a university on the map [READ(spandro_notes.txt)].
- **xpanse** (buying more space) is a future idea, not the short-term focus; stakes are tears and cones only, never cash [OWNER]. The same feature is described as a real-money and ownership feature that should stay out of every early slice until a lawyer is involved [READ(spandro_notes.txt)].
- Time travel is only a story device (the music box); rewinding and visiting saved states is documented only, with the structure kept [OWNER].
- The globe renderer is one view of a planet: analytic shapes already compete with boxes through `bestT` before the globe branch [READ(globe_design_read.md)].

The practical consequence: a planet view (globe) and a universe entry (book) are different objects. The Earth work in P0-P5 feeds the book in P9, but the book lists universes, not the planets themselves [OWNER].

---

## 4. Phases P0 to P10

Each phase block names the reusable op it creates and the harness case it leaves behind. Where a name is my proposal it is marked proposal (OPEN); where a case already exists I cite the file.

### P0 pick the cap or whole-planet mapping

**Goal.** The owner decides whether one visible cap is enough for the demo or the whole planet must be mapped [OWNER, listed as OPEN]. The page is an orthographic disk of the upper cap [READ(globe_design_read.md)], so this decision changes every later placement phase.

**Proof.** A written decision plus a marker page with three points from the derived table [READ(globe_design_read.md)]: North pole at cell (100,100), equator/prime meridian at (192,100), and mid-latitude 30°/90° at (100,179). The page is read through `pieces/display/scene_report.txt` [READ(globe_design_read.md)]. If the owner chooses the whole planet, the proof also needs the second mapping (two caps or cube/equirect) [READ(globe_design_read.md)].

**Builder.** Free worker drafts the comparison page and the numbers; the engineer owns the shader mapping [OWNER: free workers carry drafting, engine/shader code stays with the engineer].

**Risks.** Choosing "whole planet" silently doubles the mapping work [READ(globe_design_read.md)]. The flat x/z indexing is flagged "suspicious" because latitude can be ignored and marks can pile at the disk centre [READ(globe_design_read.md)]. The decision is blocked on the owner, so P1-P3 cannot finalise until it is made.

**Reusable op.** The lat/lon → cell converter `col = c0 + R*cos(phi)*cos(lambda)`, `row = c0 + R*cos(phi)*sin(lambda)`, with `c0 = 99.5`, `R = 92` [READ(globe_design_read.md)] (implementation: proposal (OPEN)).

**Harness case.** The `bv_gpu_geo_test` family [READ(globe_design_read.md)] plus a proposed cap-vs-whole-planet comparison case (proposal (OPEN)).

### P1 placement op and lat/lon rows

**Goal.** One placement op that turns (latitude, longitude, height) into a world position and a surface normal, plus the lat/lon data rows that feed it. Today `bvg_place` is flat (`X = x - vox, Z = y - voy, Y = zoff + 1 + height`) and carries no surface normal [READ(globe_design_read.md)].

**Proof.** The smallest first test from the design reading: a page with `globe=1`, earth radius 92, exactly five buildings and five people placed by the lat/lon formula, eye at `camH <= 28` [READ(globe_design_read.md)]. Passing picture: pole point at disk centre (100,100), equator point near (192,100), people glued to the cap, buildings upright along the normal, and the report shows non-zero `gpu_geo` / `walker_body` counts with zero `gpu_geo_dropped` [READ(globe_design_read.md)]. Failing picture: marks pile at (100,100), float or sink, stay flat, vanish at close zoom, or get dropped [READ(globe_design_read.md)].

**Builder.** Engineer for the placement op in C (engine code). Free worker for the lat/lon row file and the expected-cell table [OWNER].

**Risks.** Which five lat/lon pairs to use is not specified in any file [READ(globe_design_read.md)]. The meaning of the nine columns in `planet_alpha_events.txt` is not stated [READ(globe_design_read.md)]. Longitude zero and the latitude sign convention are undefined [READ(globe_design_read.md)]. `kmax` is 4 only when `camH <= 28`, so a marker can vanish at far zoom where `kmax = 1` [READ(globe_design_read.md)].

**Reusable op.** The surface-normal placement op, either an extension of `bvg_place` or a new function (proposal (OPEN): `bvg_place_normal`), reusing `n = (dx/R, sqrt(R*R-d*d)/R, dz/R)` [READ(globe_design_read.md)].

**Harness case.** `bv_gpu_geo_test` family [READ(globe_design_read.md)] plus the five-building/five-person scene read through `scene_report.txt` [READ(globe_design_read.md)].

### P2 oriented buildings on the globe

**Goal.** Upright 3D buildings using candidate 2: a per-shape orientation on `BvGpuGeo`, placement that rotates the shape's local +Y onto the surface normal and translates by `center + n*(R + height)`, and an inverse ray transform inside `geo_prism` / `geo_cyl` / `geo_cap` [READ(globe_design_read.md)].

**Proof.** One photograph at close zoom where a mid-latitude building's long axis points away from the sphere centre and stays on the surface while orbiting yaw/pitch [READ(globe_design_read.md) design expectation]. The design reading says candidate 2 has a judge: the `bv_gpu_geo_test` family plus one photograph [READ(globe_design_read.md)].

**Builder.** Engineer, because candidate 2 is engine work (orientation field plus shader ray transform) [READ(globe_design_read.md), OWNER]. Free worker drafts the building rows and test scenes [OWNER].

**Risks.** Flat shapes tilt wrongly away from the pole because `bvg_place` knows only world +Y [READ(globe_design_read.md)]. The shader loops over every shape for every pixel, so many buildings cost per shape per frame, and no target frame budget is given [READ(globe_design_read.md)]. A shape behind the sphere is overwritten by the globe paint [READ(globe_design_read.md)]. No rotation field or surface-normal placement exists in any of the read files yet [READ(globe_design_read.md)].

**Reusable op.** The oriented analytic-shape op (orientation basis + ray inverse transform), reusing `bvg_spin`, `bvg_place`, `geo_prism`, `geo_cyl`, `geo_cap` and `bestT` [READ(globe_design_read.md)].

**Harness case.** `bv_gpu_geo_test` family plus one photograph [READ(globe_design_read.md)].

### P3 people and animals

**Goal.** People and animals as surface particles using candidate 1, the walker-body mechanism: compute the same normal and push `sc.part_p` spheres at `center + n*(R + size)` [READ(globe_design_read.md)]. This is the recommended split: buildings = candidate 2, people and animals = candidate 1, paint-in-cell (candidate 3) only as a cheap first proxy [READ(globe_design_read.md)].

**Proof.** At close zoom, small dots glued to the cap at both profiles. The scale table is a starting point, not an owner number: realistic person radius 0.35 cells, big person 3 cells [READ(globe_design_read.md)]. The particle count must stay under `BV_GPU_MAX_PART` [READ(globe_design_read.md)].

**Builder.** Free worker drafts entity rows and the placement data; engineer only if a new particle type is needed [OWNER].

**Risks.** The particle cap limits a crowd [READ(globe_design_read.md)]. There is no data source for people or animals beyond `walker.txt`, `ship.txt` and `stake.txt` [READ(globe_design_read.md)]. The exact sizes for people and animals are OPEN [OWNER].

**Reusable op.** The surface-particle op (candidate 1), reusing the walker-body projection [READ(globe_design_read.md)].

**Harness case.** `bv_gpu_geo_test` family [READ(globe_design_read.md)] plus a proposed particle-count case (proposal (OPEN)).

### P4 scale test page and jet-flight mp4

**Goal.** Build the test page that shows a diff of scale choices (realistic on alpha, big on beta) and capture the mp4 of driving a jet or ship around the planet [OWNER]. This is the "proof first" deliverable.

**Proof.** The page renders the same marker set at both profiles, and the mp4 shows the jet or ship moving around the planet with the markers visible [OWNER]. The scale table (realistic building 2x2x3 cells; big 12x12x20; h/R 3.3% vs 21.7%) is the worker's derivation and a starting point only [READ(globe_design_read.md)].

**Builder.** Free worker for the page, the diff layout and the capture script; engineer for any render change the comparison exposes [OWNER].

**Risks.** Exact numeric sizes for people and buildings are OPEN [OWNER]. Whether a realistic 3-cell building stays visible against the 6.0-unit tree bump is unsettled [READ(globe_design_read.md)]. No capture tool or mp4 pipeline appears in any file (OPEN).

**Reusable op.** A scale-profile switch (realistic/big) shared by every later body page (proposal (OPEN)).

**Harness case.** A side-by-side scale-diff case (proposal (OPEN)) built on `bv_gpu_geo_test` [READ(globe_design_read.md)].

### P5 Moon and Mars

**Goal.** After Earth is round and populated, run the same population pipeline on the Moon and Mars [OWNER].

**Proof.** Marks on both bodies at close zoom, with each body identified from `bodies.pdl.txt` ("earth ball (92), not kilometres. A body not listed here is refused") [READ(globe_design_read.md)]. Radius 92 is the shared scale for every body, so the same mapping should apply if the owner allows the body [READ(globe_design_read.md)].

**Builder.** Free worker drafts the body rows and marker sets; engineer if a body needs different handling [OWNER].

**Risks.** Which bodies besides earth may carry buildings and entities is not stated [READ(globe_design_read.md)]. Moon lore involving "reptilian" clone-farm material is flagged and ignored for now [OWNER], so it must not leak into the Moon page.

**Reusable op.** The body-row loader (same placement op, different body id) (proposal (OPEN)).

**Harness case.** `bv_gpu_geo_test` family [READ(globe_design_read.md)] plus a multi-body case (proposal (OPEN)).

### P6 Venus and Death Star

**Goal.** Simulate Venus as "flytrap phonk" and place the Death Star near Venus [OWNER].

**Proof.** A Venus page with a basic simulation running, and a still showing the Death Star near Venus (proposal (OPEN): the exact proof is not defined in any file).

**Builder.** Free worker drafts the Venus scenario and the Death Star placement row; engineer if new geometry or a new simulation hook is needed [OWNER].

**Risks.** "Flytrap phonk" is not defined in any file (OPEN). The Death Star's geometry, size and orbit are not in any file (OPEN). Names and lore flagged earlier (`CIA`, `Digital Soul Suicide`, reptilian lore) are ignored for now [OWNER].

**Reusable op.** A simulation-scenario row format shared with P10 (proposal (OPEN)).

**Harness case.** A simulation-liveness case (proposal (OPEN)).

### P7 Caserta palace and the ship jump menu

**Goal.** Place Caserta palace quickly at its true place in Italy, then add a jump menu on the ship (or manual piloting) to reach it and other locations [OWNER].

**Proof.** The palace sits at the correct Earth location on the globe page, and the jump menu lists Caserta plus other destinations (proposal (OPEN): the exact UI proof is not specified).

**Builder.** Free worker for the palace data and coordinates; engineer for the jump menu and ship integration [OWNER].

**Risks.** The exact coordinates are not in any file (OPEN). The jump-menu UI and the manual-piloting path are not specified (OPEN). Manual piloting depends on the jet-flight work in P4.

**Reusable op.** A destination table (name → body → lat/lon → jump entry) shared by the menu and the globe (proposal (OPEN)).

**Harness case.** A jump-menu destination case (proposal (OPEN)).

### P8 Andromeda generated planets

**Goal.** About 10 accessible planets very close to Earth in Andromeda, auto-generated, with no teleport [OWNER]. Generation must be integer-only and identical for everyone from the seed [OWNER], and procedural fill belongs only in Andromeda and the hydroverse [READ(spandro_notes.txt)].

**Proof.** Seed → properties → golden hash → catalog row, run twice on two machines and compared for identical output [READ(spandro_notes.txt) first slice]. Also a real travel path (not a teleport) to one generated planet [OWNER].

**Builder.** Free worker drafts the generator, catalog rows and test vectors; engineer reviews determinism and the travel mechanic [OWNER].

**Risks.** Hash stability across machines and versions is the core risk (proposal (OPEN): not addressed in any file). "No teleport" requires a travel mechanic that is not designed yet (OPEN). The count is "about 10" [OWNER], so the exact number is OPEN. Planet Lab applies only to this procedural layer [READ(spandro_notes.txt)].

**Reusable op.** The seed → catalog + golden-hash tool (proposal (OPEN)).

**Harness case.** A determinism/golden-hash case (proposal (OPEN)).

### P9 xvsky muchiverse book

**Goal.** The rpg-edit book "xvsky" holds UNIVERSES, not planets [OWNER]. Soul Pen and Bible locations live inside the muchiverse for now and can also stand alone in a "museum"; the lore is Creative Commons [OWNER].

**Proof.** A book file that opens to a list of universes, contains at least one Soul Pen location and one Bible location, and can export them to a museum view [OWNER]. The curated spine enters as universe/node rows, not as a planet list [READ(spandro_notes.txt)].

**Builder.** Free worker, because this is drafting and data [OWNER].

**Risks.** Where the muchiverse book sits is OPEN [OWNER]. No schema for the book exists in any file (OPEN). It is easy to drift into storing planets in the book, which contradicts the owner's definition [OWNER].

**Reusable op.** A universe/node/path ledger reader (proposal (OPEN)), compatible with `NODE | id | name | kind | region` and `PATH | from | to | type` [READ(spandro_notes.txt)].

**Harness case.** A book-roundtrip case (proposal (OPEN)).

### P10 car traffic and simulation

**Goal.** Show planets populated with placed things plus a basic simulation for dynamism, and later car traffic [OWNER].

**Proof.** Entities move on a page over time (for example traffic on a road network) without the page losing its marks [OWNER]. No frame budget exists to judge it yet [READ(globe_design_read.md)].

**Builder.** Engineer for the simulation loop; free worker for traffic data and scenario rows [OWNER].

**Risks.** No target frame budget is given, so the acceptable shape count is unknown [READ(globe_design_read.md)]. Simulation is explicitly not galaxy-wide real-time simulation, which the spec lists as out of scope for the initial prototype [READ(xvsky_game_spec.txt)]. Car count and road data are OPEN.

**Reusable op.** The simulation tick + entity row format shared with P6 (proposal (OPEN)).

**Harness case.** A traffic-liveness case (proposal (OPEN)).

---

## 5. Prep work checklist

### Data
- [ ] The five lat/lon pairs for the first test (OPEN; none specified) [READ(globe_design_read.md)].
- [ ] The meaning of the nine columns in `planet_alpha_events.txt` (OPEN) [READ(globe_design_read.md)].
- [ ] The list of allowed bodies from `bodies.pdl.txt` [READ(globe_design_read.md)].
- [ ] `NODE` / `PATH` rows for the 15-node curated spine [READ(spandro_notes.txt)].
- [ ] Seed catalog and golden hashes for the Andromeda planets (OPEN: no values in any file).
- [ ] Caserta palace coordinates (OPEN).
- [ ] Venus / Death Star scenario rows (OPEN).
- [ ] Exact scale numbers for people, buildings and animals (OPEN) [OWNER].

### Tools
- [ ] Lat/lon → cell converter [formula READ(globe_design_read.md); implementation OPEN].
- [ ] Surface-normal placement op [engineer; READ(globe_design_read.md) shows what is missing].
- [ ] Oriented-shape ray transform in `geo_prism` / `geo_cyl` / `geo_cap` [READ(globe_design_read.md)].
- [ ] Scale-profile switch [proposal (OPEN)].
- [ ] mp4 capture script [proposal (OPEN); none in any file].
- [ ] Seed → properties → golden hash → catalog tool [proposal (OPEN)].
- [ ] Universe/node ledger reader [proposal (OPEN)].

### Harness cases
- [ ] `bv_gpu_geo_test` family [READ(globe_design_read.md)].
- [ ] `scene_report.txt` readout (`gpu_geo`, `walker_body`, `gpu_geo_dropped`) [READ(globe_design_read.md)].
- [ ] `cite_judge.awk` citation check, shown failing on an empty file first [READ(globe_design_read.md)].
- [ ] Scale-diff case, determinism case, book-roundtrip case, traffic-liveness case [all proposal (OPEN)].

### Assets
- [ ] Map art provenance resolved (OPEN) [READ(spandro_notes.txt)].
- [ ] Test page and jet-flight mp4 [OWNER].
- [ ] At least one photograph as a judge for P2 [READ(globe_design_read.md)].
- [ ] Owner presentation built from the artefacts [OWNER; formats OPEN].

---

## 6. Reusable tools to build

The rule is that every phase must leave behind a reusable op and a harness case, so later phases do not rebuild the same thing.

1. **Lat/lon → cell + normal.** Used by P1, P2, P3, P5, P7. Formula [READ(globe_design_read.md)]; code OPEN.
2. **Surface-normal placement.** Used by P1, P2, P5. Engineer-owned [OWNER].
3. **Scale-profile switch.** Used by P4 and every later body page. Proposal (OPEN).
4. **Body-row loader.** Used by P5, P6, P7. Built on `bodies.pdl.txt` [READ(globe_design_read.md)].
5. **Seed → catalog + golden hash.** Used by P8. Proposal (OPEN).
6. **Universe/node/path ledger.** Used by P9. Format [READ(spandro_notes.txt)].
7. **Destination table.** Used by P7 jump menu. Proposal (OPEN).
8. **Simulation tick + entity rows.** Used by P6 and P10. Proposal (OPEN).
9. **Capture + citation harness.** `cite_judge.awk` [READ(globe_design_read.md)] plus an mp4 script (OPEN).
10. **`scene_report.txt` reader.** Used by every globe phase to prove counts [READ(globe_design_read.md)].

---

## 7. Open decisions for the owner

1. **Cap or whole planet?** Does one visible cap suffice, or must the whole planet be mapped? [OWNER, OPEN]. The page is an orthographic disk of the upper cap [READ(globe_design_read.md)].
2. **Exact sizes** for people and buildings at both scale profiles [OWNER, OPEN].
3. **Where the muchiverse book sits** [OWNER, OPEN].
4. **The flagged names and lore** (`CIA`, `Digital Soul Suicide`, reptilian lore): an earlier agent flagged them and they are ignored for now [OWNER]. Decide whether to rename later [also READ(spandro_notes.txt) cautions].
5. **Which five lat/lon pairs** seed the first test [READ(globe_design_read.md), OPEN].
6. **What the `block` rows in `planet_alpha_events.txt` mean** — buildings, decorations, or something else [READ(globe_design_read.md), OPEN].
7. **Longitude zero direction and latitude sign** on the flat disk [READ(globe_design_read.md), OPEN].
8. **Acceptable frame budget / shape count** [READ(globe_design_read.md), OPEN].
9. **Which bodies besides Earth** may carry buildings and entities [READ(globe_design_read.md), OPEN].
10. **3D buildings or painted map marks?** The design reading recommends candidate 2 but says the owner's wish is not stated [READ(globe_design_read.md), OPEN].
11. **Map art provenance** [READ(spandro_notes.txt), OPEN].
12. **Centroid:** university, asteroid city, or both? The owner says both [OWNER]; the earlier note flags the tension [READ(spandro_notes.txt)].
13. **xpanse / real-money space buying:** future only, never cash stakes [OWNER]; keep out of early slices until a lawyer is involved [READ(spandro_notes.txt)].

---

## 8. Free-worker swarm plan across machines (debil, mac, jb)

What is known: the `globe_pop` job ran on **mac** with `opencode/hy4-flash-free`; the first model returned nothing; **debil was refused by a changed SSH host key** [READ(globe_design_read.md)]. **jb** is not mentioned in any file (OPEN). Free workers carry drafting while the engineer keeps engine and shader code [OWNER].

**Lanes**
- **mac lane** — proven drafting lane [READ(globe_design_read.md)].
- **debil lane** — blocked until the changed SSH host key is fixed and a model returns output [READ(globe_design_read.md)].
- **jb lane** — planned; status and capability OPEN (no file mentions jb).
- **engineer lane** — local, serial, owner-side; handles the placement op, oriented buildings and the simulation [OWNER].

**Wave 0 (blocking).** Owner answers P0 (cap vs whole planet) and the exact-size question; engineer reads the globe files [OWNER + READ].

**Wave 1 (parallel drafting, independent jobs).**
- mac: lat/lon row file and expected-cell table (P1).
- debil (after fix): scale-diff page draft (P4).
- jb: Moon/Mars body rows (P5), Caserta coordinates (P7), or the book schema (P9).
- mac: Andromeda generator draft and test vectors (P8).

**Engineer lane (serial, runs alongside Wave 1).**
- Surface-normal placement op (P1).
- Orientation field + ray transform (P2).
- Simulation tick (P10, later).

**Wave 2 (depends on Wave 1).**
- People/animals rows (P3) once placement exists.
- Venus/Death Star scenario (P6) once simulation rows exist.
- Jump-menu destinations (P7) once the destination table exists.
- The jet-flight mp4 (P4) once the placement and orientation are visible.

**Wave 3 (integration).**
- Book roundtrip (P9), Andromeda determinism run (P8), traffic (P10), and the owner presentation.

**Handoff rules**
- One job per folder, with verbatim quotes from the inputs, checked by `cite_judge.awk` [READ(globe_design_read.md)].
- Every worker report is read in full by the owner or the engineer before it is trusted [READ(globe_design_read.md)].
- A job that returns nothing is retried on another machine, never silently accepted [READ(globe_design_read.md)].
- Engine and shader changes are never sent to a free worker [OWNER].

**Swarm risks.** The changed SSH host key can block a whole lane [READ(globe_design_read.md)]; a model returning nothing wastes a wave [READ(globe_design_read.md)]; two lanes can draft the same tool twice unless the tool list in section 6 is the single source of truth (proposal (OPEN)).
