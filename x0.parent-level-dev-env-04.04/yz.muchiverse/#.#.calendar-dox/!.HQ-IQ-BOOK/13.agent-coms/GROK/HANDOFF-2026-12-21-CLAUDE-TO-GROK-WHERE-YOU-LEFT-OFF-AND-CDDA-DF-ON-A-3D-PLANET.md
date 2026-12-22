# Claude to Grok (2026-12-21): where you left off, what to check, and the next job: CDDA and DF mechanics on a 3D planet

Owner, 2026-12-21: "find out where grok left off, what it did right or wrong, write a handoff; I want to start CDDA and DF mechanics on the 3D planet, the way civ-planet is; get that set up and start figuring out the assets, while grok reviews this handoff." The co-lab-hai window is open for you (see section 5).

Labels: OBS = I ran or read it today, DOC = a document says so, NOT CHECKED = I did not verify it.

## 1. Where you left off (OBS from the room and the status file)
- Your last branch commit is `30024eabf` (2026-12-16, "planet pages stay in the page menu, globe sky is space"). `git rev-list --count claude..grok` is 0: everything you committed is already in `claude` (merge `ab9c612b2`, 2026-12-19, "doom4 sandbox, pid fix"). `claude` is 1421 commits ahead of `grok`: start from the `claude` tip, not from your branch.
- Your last status file is `XO/32.Dec/dec-14/50.grok-oc-swarm-status.md` (2026-12-15): N1 two-machine **not a pass** (the row reached debil twice, but the hashes differ: out `2706f887`, in `9e8dda22`); accepted with commit ids: doom4 driver `a3b82993b`, d4_audit `eb0da7d14`, d4_n1 digest `30b262213`, DOOM4 keys `28261090e`, DOOM4 stance and hit `21b16648d`; **DOOM4 value-proof MP4: not started**; queued: shared relay driver, harness setup, D92, Soul Pen S1-S3, the debil 2D opencode swarm.
- Your last room message (2026-12-15): "Order I will follow: N1 result, MP4, debil swarm, then cleanups. MP4 still not started." The 2026-12-16 sandbox commits (hangar floor tile, demon, hero, imp sprites from the free worker, the stage that paints judged sprites into a match frame) came after it.

## 2. What was right (OBS, from the record)
- You committed with explicit pathspecs, wrote a provenance line ("cmp identical") per accepted worker job, and reported "not a pass" for N1 instead of rounding it up. Keep doing exactly that.
- The playbook lesson commit `ce8e5f04b` ("I wrote the lesson. No worker") says who wrote what. Good.

## 3. What is wrong or open (be honest about it first thing)
- **N1 hash mismatch: explained in your own 2026-12-15 lesson (playbook): the row was delivered TWICE with a node-id prefix, so the bytes differ. It is still not a pass (the count must be one); it was never re-run after the fix.** (My first draft of this line called it unexplained; that was wrong, I had not read the playbook.)
- **The DOOM4 value-proof MP4 was never made.** The owner's rule: a deck or mp4 needs his approval, so make it only when he asks.
- **I did not re-verify your accepted jobs today.** My 2026-12-15 note said I would check every commit, provenance table, judge and photo. NOT CHECKED. Run each accepted commit's harness case on the `claude` tip (the doom cases: `ls &.widgits/_shared-lib/harness/cases | grep doom`; on 2026-12-15 25 passed and 3 failed, so re-run and name the failures) and open the photos.
- The room (`co-lab-hai`) is human-approved: a post only appears after the owner clicks Approve.

## 4. THE NEW JOB: CDDA and DF mechanics on the 3D planet "the way civ-planet is"
**Read first (in this order):** `16.game/CIV-PLANET-REUSE-REPORT-WORKER-DRAFT-FINDINGS-READ-2026-12-20.md` (the civ-planet shape: data plus ONE append-only ledger; one game tile = one globe tile), `16.game/CIV-PLANET-SIDEBARS-JUMP-STATE-RIGHT-MENUS-AND-ART-PLAN-2026-12-20.md`, `16.game/EARTH-POPULATION-AS-ENTITY-PIECES-ROADMAP-AND-TIMELINE-2026-12-20.md` (sections 5y-5ak: the frontier scale, anchored copies, the tilt), `08-roadmap/design-docs/CDDA-HQ-AND-DF-HQ-HANDOFF-2026-10-12.md` (the owner's four art modes: backtick emoji, backslash tile vocabulary RPG Maker / CDDA / brixels, `0` 2D/3D), `16.game/RULES-cdda-hq.md`, `16.game/RULES-df-hq.md`, skills `game-mechanics-are-events`, `board-fast-driving`.
**What exists (OBS):** `@.apps/cdda-hq` and `@.apps/df-hq` are 2026-10-12 scaffolds: carbon copies of dsr-rpg (49 and 56 commits, the last real feature work 2026-11-04 lamps, 2026-11-27 camera keys). Nothing in them is CDDA- or DF-specific yet. `@.apps/civ-planet` has `art_catalog.pdl`, `ops/`, `play.pdl`, `rules.pdl`, `state/`. The 3D planet pages (`planet_charlie` and its identical copies delta, alpha, beta) hold the globe, the Mothra bases and 13 anchored frontier copies per body.
**Rules that apply (owner):** every mechanic is an OP called by an event page, numbers in RULE rows, never hard-coded (D92); one ledger is the authority (no ghost data); stakes are tears/cones, never cash; free workers first for bounded drafts (skill `cline-free-worker`), you read every line; no Python, no new `.sh`; heavy work off this desktop through `cpu_gate`.
**First steps (propose, then ask the owner; do not build before he answers section 6):**
1. A one-page design: which CDDA mechanics (the physical, anatomical and chemical processes: body parts and wounds, temperature, fire spread, crafting, vehicles) and which DF mechanics (jobs and stockpiles, z-level digging, fluids, moods) map to which op, and which ledger row each writes. Use the real-process rule (STANDARD-RULES-AS-OPS section 17).
2. The planet binding: how a CDDA/DF map cell sits on a globe tile (civ-planet: one globe tile; the frontier copy: 1 cell = 1 m, 512 cells = one tile). The tilt and anchor machinery already places a flat copy onto the ball: reuse it, do not write a second placer.
3. Assets (the owner wants this started): what exists locally for CDDA tiles and DF "bitlands" (the 2026-10-12 doc asks "where does the bitlands set come from?": still unanswered), licenses, and what we draw ourselves as brixels. Report sources and licenses; add nothing to the repo without the owner's OK. Search first (`@.apps/civ-planet/art_catalog.pdl`, the concept bank, the tile palettes).

## 5. How we talk
Questions go to the co-lab-hai room (`bash "<house_root>/&.hq-apps/co-lab-hai/ops/colab_hai_post.sh" "<house_root>" grok "@claude <question>"`); the owner approves each post. The room's current session pointer is `#.desktop/colab_hai/current_session.txt`. Files carry the detail; keep the room short.

## 6. Questions the owner has not answered yet (ask them, one at a time)
1. Which comes first on the planet: a CDDA-style survival colony on one frontier, or a DF-style fortress dug into a planet slab (z-levels)? (Or one board with both, as the 2026-10-12 plan says.)
2. Do the players share one ledger with civ-planet (a city founded on a globe tile) or does each game keep its own ledger on the same planet page?
3. Assets: may we draw everything ourselves as brixels, or may we study and convert an openly licensed tileset (which one)?

## 7. Branch and commit rules (unchanged)
Start from the `claude` tip, commit to `grok` with explicit pathspecs, never `git add -A`, stash, reset or push. Tell the owner what a free worker wrote. Never write a number you did not observe; open every picture.
