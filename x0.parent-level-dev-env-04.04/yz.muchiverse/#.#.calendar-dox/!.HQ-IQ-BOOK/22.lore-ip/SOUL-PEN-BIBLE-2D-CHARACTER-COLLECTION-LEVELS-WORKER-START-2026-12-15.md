# Soul Pen / Bible 2D character-collection levels, using the RPG Maker maps: how a free worker starts (2026-12-15)

**Status: this was NOT in the DOOM4, Monverse or return handoffs.** It is an owner direction from 2026-11-05 (TSOTS = Bible levels + capture characters as pals via cursword; Soul Pen after Revelation) with docs but no running job. This file is the starting point; a worker or Grok can pick it up with no other context.

## What already exists (verified by file name, 2026-12-15)
- Lore and definitions: `22.lore-ip/TSOTS-DEFINITION-AND-PLAYER-LOOP.md`, `SOUL-PEN-LORE-SUMMARY-2026-11-05.md`, `BOOK-BY-BOOK-SUMMARIES-AND-WORLD-RULES-2026-11-05.md`, `MAP-ATLAS-VISUALS-LORE-AND-MAPS-TO-MAKE-2026-11-05.md`, `16.game/TSOTS-SECRETS-VISION-SUMMARY-2026-11-05.md`. Skills: `soul-pen-lore`, `tsots-game-map`.
- Maps: **98 imported RPG Maker MV maps** from the owner's "The Sword of the Spirit", in `@.apps/piececraft-hq/pieces/system/maps/tsots/` (names in each `extrusion.pdl`). `map071` = 42x52, the 4-player classic board (chimochio 4x4). Import path = `map.txt`, `cells.*`, `layers.txt`, `events.txt`, `extrusion.pdl`.
- **No imported map is a Bible level** (no Eden, Ark, Exodus, Gospel). Closest: 070, 050, 058, 068, 005. The Bible levels are NEW maps to make (per `TSOTS-GAME-FAMILY-AND-LEVEL-MAP-2026-11-05.md` section 2).
- Capture/possession mechanic: xelector possession (`possessed_id`, one authority), cursword good/evil; "loyalty capture" is designed only.
- Game rules are OPS called by event pages (D92); levels are event pages edited in blueprintz / rpg-edit-hq. Play inside the editor via the Play button (game = data + ledger). Make new games with `game_new_op` (kind ledger|realtime|editor) on the shared `game_core`.
- Owner rules for art: new levels only, never write into `rmmv-www-img`; test overlays in a scratch house; generated content draws on lore cues and is labelled READ vs DOC; family content; no cash value.

## Gaps (what must be built)
1. No Bible level maps. 2. Capture-as-pal is a design, not a verb: needs an op (real process named, D92 section 17), an event page, a ledger row type, a harness case. 3. No single/multi-player proof for any TSOTS level (same gap the games-methodology job addresses). 4. RMMV events to house event pages conversion is described, not shown working end to end.

## Worker start: first three jobs (free workers; each judged; copies only, never live repo or xyzfs/users)
| Job | Worker writes | Judge (shown failing first) |
|---|---|---|
| S1 inventory digest | `tsots_maps_inventory.txt`: per map number, name, size, role, which mention a Bible theme, from COPIES of the 98 `extrusion.pdl` + the family doc | `cite_judge.awk` (EVIDENCE quotes verbatim) + a count check of 98 rows |
| S2 Bible level design pack | for 5 levels (Eden, Ark, Exodus, Gospel, Revelation gate): `levels.pdl` rows (name, size, theme, captures available, win rule), each rule naming the ops it calls | C judge: every rule names an existing op or is flagged NEW; sizes within the engine limit; no map overwrites an existing id |
| S3 capture verb spec + op | `capture_op.c` (capture a character as a pal: ledger rows CAPTURE_TRY / CAPTURE_OK, odds from RULE rows, pure op) | C hand-value judge (fixed seed gives fixed outcome; ledger sum rules; replay reproduces; hand-edited ledger refused) |
Then: S4 build ONE level map from S2 (small, 20x20) in a scratch house; S5 harness case that plays it single-player to the win rule; S6 two seats on two machines (LAN, same method as DOOM4 N1); S7 photo + narrated MP4 (EN voice, JA subs, encode on debil).
Recipe: `oc_job_new_op <name> <debil|mac> <task> <out> "<judge>" <inputs...> > x.job.pdl`, run with `oc_job_op`, model `opencode/subq-savant-1.4-free`. Provenance (cmp vs worker output) in every commit.

## Hand this to
Grok after DOOM4 N1 to N7 (or a separate Grok worker), or Claude on return. Start with S1 (read-only, cheap, no risk).
