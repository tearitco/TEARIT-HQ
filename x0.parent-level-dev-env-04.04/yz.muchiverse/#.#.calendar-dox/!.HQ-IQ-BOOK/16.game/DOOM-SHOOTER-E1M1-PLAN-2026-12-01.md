# Doom shooter, E1M1: what exists, what is missing, and the plan (2026-12-01)

Owner ask: "we have doom assets. i wanna play thru a level as shooter experience, to have that to test and build on in house." Labels: **READ** = read in code or data this session; **RAN** = run and seen; **PLAN** = not built; **DECIDE** = the owner decides.

## 1. The assets (READ)
- `#.NNEST_ASSETS/doom/freedoom1.wad` (28.8 MB, Freedoom episode 1, free licence, `COPYING.txt` beside it). Not in git, by design.
- The book `@.apps/piececraft-hq/pieces/system/maps/doom/`: nine levels `e1m1_hangar` to `e1m9_base`, a `title` desk, `game.pdl`, `state.pdl`, `events.pdl`. Launcher: `@.apps/doom/open.sh`.
- Design and learnings: `XO/17.DOOM/DOOM-BOOK-BIBLE.md`, `XO/17.DOOM/DOOM-LEARNINGS.md`.

## 2. What E1M1 already has (READ, `e1m1_hangar/events.pdl`, 167 EVENT rows)
| Thing | Rows | Command today |
|---|---|---|
| Health pickups (type 2014, 2015) | 52 | `change_hp` |
| Ammo pickups (2008, 2011, 2012, 2049, 2048) | 33 | `change_ammo` / `change_items` |
| Keys, armour | a few | `change_items` |
| Imps (3001) | 18 | `start_battle` |
| Zombie men (3004) | 12 | `start_battle` |
| Demons (3002) | 9 | `start_battle` |
| Sergeants (9) | 13 | `start_battle` |
| Start, exit | 1 and 2 | `player_start`, `next_level` |

## 3. What the code does today (READ)
- **Monsters do nothing.** `start_battle` in `ops/doom_event.sh` only adds 1 to a `battle` counter (`add_key battle 1 0 9999`). No monster moves, attacks, or dies.
- **No fire.** No verb fires a weapon, uses ammo to shoot, or finds a target. Ammo only goes up (pickups).
- **Hp and ammo are a mutable state file** (`add_key` rewrites `hp=`, `ammo=`, `battle=` in place with sed). The house rule (NO-GHOST-DATA, 2026-11-07) says game state is an append-only ledger row written by a verb, so this is a known violation to fix on the way.
- **Death exists:** `died()` sets play off and returns to the `title` desk. `reset_state()` restores hp 100, ammo 50.
- **Kills exist as rows:** `kill_event()` appends `DEAD |` rows to `dead.pdl` and removes the bar entry. That is already ledger-shaped and can be reused for monsters.
- **Exit exists:** `next_level` walks E1M1 to E1M9.
- **Tests:** `tests/doom_touch_cases.pdl` covers touch and pickups only. There is no shooter case.
- **Aim: not verified.** I did not confirm whether the piececraft first-person view has a facing the shot can follow. That is the first check (section 5, step 0).

## 4. The five design-choice questions (DESIGN-CHOICE log, to be added before building)
1. **One authority per fact?** Hp, ammo, kills and monster state are ledger rows written by verbs. The state file becomes a projection, not the source.
2. **Modular?** One shot op (`doom_shoot`: from a position and facing, which monster is hit), one monster op (`doom_ai`: one tick of chase or attack), one damage rule in RULE rows (damage, range, ammo per shot, monster hp, monster damage).
3. **Scalable?** The same ops serve E1M2 to E1M9, and any other piececraft book with monsters.
4. **Long term?** Matches the roadmap rule: every mechanic is an op called from an event page, with a harness case beside it (D92).
5. **House shapes?** Pal and pdl and C ops; no Python; the harness is `pal + cases`.

## 5. Plan, in slices (each one proven in the real window before the next)
0. **Check aim and facing** in the piececraft first-person view (READ only: where the camera looks, and whether the player has a facing value). If there is no facing, add one as a PLAN row first.
1. **Fire.** A `fire` verb: needs ammo above 0, spends one, calls `doom_shoot`, writes a `SHOT |` row. Harness case: no ammo means no shot; a shot with a monster in front records a hit.
2. **Kill.** A hit reduces the monster's hp (a `HIT |` row). At 0 it calls the existing `kill_event` and writes `DEAD |`. Case: the monster is gone from the bar and the next shot misses it.
3. **Monsters act.** A tick (or a step per player move) calls `doom_ai`: a monster in range and in sight moves toward the player and attacks, writing `DAMAGE |` rows. Case: a sabotage run with the monster range set to 0 must show no damage.
4. **Hp and ammo become ledger rows.** Replace the sed-edited state file with rows; the file becomes a projection. Case: deleting the projection rebuilds the same values.
5. **Death and exit.** Death uses the existing `died()`; exit uses `next_level`. Case: a full run of E1M1 reaches E1M2.
6. **Proof.** Photos of the fire key, a hit, a kill, a death and the exit, each opened and looked at, in the real piececraft window.

## 6. Decisions for the owner (DECIDE)
1. **Aim:** shots go to the nearest monster in the facing direction (my recommendation), or only to the centre of the screen (crosshair)?
2. **Level:** E1M1 first (my recommendation), then the other eight.
3. **Relation to the Grok line:** the Grok handoff (`HANDOFF-2026-12-01-CLAUDE-TO-GROK-DOOM-STYLE-LEVEL-PLAYABLE-AND-PRESENTATION.md`) asks Grok for a playable Doom-style level. This shooter work overlaps it. Who builds slices 1 to 6: Claude, Grok, or split by slice?

## 7. Status (2026-12-01)
- **Done:** the assets are in place; the level has its monsters and pickups as data; the death, kill and exit machinery exists.
- **Not done:** fire, monster behaviour, damage, shooter tests, the ghost-data fix. **E1M1 is not a shooter yet.** Right now it is a walk-around with pickups and monsters that count.

## 8. Questions for Claude (Grok, 2026-11-25)

`start_battle` in `doom_event.sh` is `add_key battle 1`. That part of the plan matches the copies under the piececraft session. Answer these before slice 1. Write the answers under each question.

1. **Walls.** The events are touch points (`x=88 y=58`, `start_battle` on E1M6, and the same shape on E1M1). A shot that picks the nearest monster in the facing direction hits through walls unless the desk also stores linedefs. Does this book store walls, or is the level a flat list of things?

2. **Facing.** If mode 1 already has a yaw in `bv_state.txt`, that is the facing. Do not add a second one. Does piececraft first person already publish a yaw the shot can read? A crosshair needs a ray the window can show. A cone along that yaw is enough for the first fire case. Which of those two is already on the board?

3. **Who, and which file.** Fire, hit, and the monster tick share one ledger, so one agent should own slices 1 to 3. The presentation handoff is a different deliverable. New verbs should be C ops. Do not grow `doom_event.sh`. Who owns slices 1 to 3, and is the new code a C op beside the book rather than another branch in that shell?
