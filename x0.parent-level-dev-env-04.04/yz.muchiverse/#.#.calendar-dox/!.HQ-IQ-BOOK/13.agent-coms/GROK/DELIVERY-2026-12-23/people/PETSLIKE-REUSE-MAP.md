# PETSLIKE reuse map for the huum people (2026-12-23)

READ unless a line says SAID or NOT FOUND. Searches that missed are named.

## 1. Movement

READ `petslike_core.c:1166-1174` `pick_target`: `rand() % 100`. Under 32, walk toward another pet in the same room (a free cell beside them) or toward an auto door that leads to their room. Under 47, pick a random auto door. Otherwise pick a random free cell, up to 40 tries. That choice is not a replay of the ledger. It uses `rand`.

READ `petslike_core.c:1158-1164` `bfs_first`: one step along a breadth-first path over free cells, blocked by floors and other pets.

READ `petslike_core.c:1148-1151` `do_step`: sets `pet.dir` from the step, then appends `STEP|time|id|room|x|y` to `events.txt`.

READ `petslike_core.c:1183-1198` `ai_step`: if the pet is on its target, clear the target. Else take one bfs step. Then if another pet is exactly one Manhattan cell away, call `meet`. Comment on 1179: this runs on a timer when INT is off, or once per turn when INT is on.

READ `huum_people_op.c:12-13` and `:24-27`: huum already appends `TICK`, `SKATE`, `TRICK` and steers away from solid cells and other people. It does not stop and face. Petslike does not stop and face either: facing is only the direction of the last step (`:1149`), and `meet` (`:954`) does not set a direction. A huum "stop, face, then walk on" would be new: hold yaw toward the neighbour for one or more ticks, write speed 0, then resume skate.

A timed idle dwell (stand still for N ticks with no target) was NOT FOUND. Search: `idle` and `pause` in `petslike_core.c`. The hits are the clock pause and an idle engine redraw, not a pet dwell. What exists is clearing the target on arrival (`:1191`) so the next `ai_step` calls `pick_target` again.

## 2. Chat

READ `petslike_core.c:954-966` `meet`: if this pair met less than 25 seconds ago, return. Else append `MEET|time|a|b|room` to `relations.txt`. Pick `hi0`..`hi3` and `re0`..`re3` with `rand() % 4`. Run event `greet_<pet id>` trigger `hiN` for the greeter, with env `RPG_OTHER` set to the other name. The answer uses `reN`. A page runs at most once per 6 seconds (`greet_page_ms`, default 6000). Voice is allowed at most once per 2.5 seconds.

READ one real page, `mcl-hq/events/greet_pip/event_pkg/pages/page_1/event.ir.pdl:5`:
`NODE | id=1 type=mcl_pet_says | pet=pip|chat=Ha ha! Hi {other}!|voice=Ha ha! Hi {other}!`
and `cmd_1.sh:6`:
`mcl_hq.+x pet_says 'pip' 'Ha ha! Hi {other}!' 'Ha ha! Hi {other}!' "$RPG_OTHER"`

READ `petslike_core.c:1638-1641` `pet_says`: args are pet id, chat line, spoken line, optional other. `{other}` in either line is replaced. If `RPG_SAY` is unset or 1, `say` appends `name: text` to `chat.txt` (`:748`). If `RPG_SPEAK` is unset or 1, `speak` plays it. It does not append a `SAY` ledger row. The `SAY` row is `voice_say.c`, section 4.

The answer is the other pet: `meet` runs `greet_<b>` with trigger `reN` (`:965-966`).

## 3. Clock

READ `petslike_core.c:1808-1810` and `:1847`: a `time.pdl` row `AT | pet_say | 00:00 | every:30min` makes the clock call `common:pet_say`, and `clock_event` calls `net_say_all`. That forks `ops/+x/pet_net_say.+x` only when both `net_say.pdl` and that op exist. `ENABLED | 0` means the clock fires and nobody speaks. `PER_TICK` defaults to 2, capped at 6. The controlled pet is skipped while In is ON.

A huum tick can call the same shape: one opt-in data file plus one op, forked from the huum tick, with a cap on how many people speak. The pet clock itself is not a huum caller. NOT FOUND: an existing huum clock row that already fires speech. Search: `pet_say` under `@.apps/huum` (no hits in this read).

## 4. Voice

READ `voice_say.c:1-4` and `:27-44`. Arguments: package dir, house root, voice name, label, text, then optional `speed=` `pitch=` `formant=` `bright=` `warm=` `vib_hz=` `vib_cents=` `breath=` `accent=`. It writes a wav under `state/audio`, appends `SAY | ts | label | voice | speed | pitch_st | seconds | file` to `state/ledger.txt`, and writes the path to `state/last.txt`. Playback is `paplay` under `state/play.lock` with `LOCK_EX | LOCK_NB`. If the lock is taken, the wav is kept and this call does not play.

READ `pet-trainer/voices.pdl:19-20`: `KMAP | en-US-AnaNeural | af_heart | en-us`. The key is an edge-style name. The third field is the Kokoro voice.

READ `petslike_core.c:845-846`: a second speaker that finds `synth.busy` locked is dropped, not queued. Together with the 2.5 second gap at `:840` and the `voice_say` lock, two people do not talk over each other. The second line is skipped.

## 5. Tier rule

READ `16.game/TEAR-IT-RANCH-PET-CHAT-DESIGN-2026-12-08.md:16-17`. Tier 0 chooses the reply from the pet's rows with fixed templates, same state, same reply. Tier 1 may rephrase that line and must not change a number. Search of `17.ai` for the words "Tier 0": NOT FOUND.

## 6. Reuse table

| What huum needs | Existing piece | New |
|---|---|---|
| Stop and face a neighbour | NOT FOUND as a petslike behaviour. Facing today is the last step, `petslike_core.c:1149`. Huum steer is `huum_people_op.c:24-27`. | A yaw hold and a zero-speed SKATE row. |
| Walk on after the greeting | `ai_step` clears the target and picks another, `petslike_core.c:1191` and `:1167`. | Call that after the hold, still writing SKATE rows. |
| A greeting pair | `meet` plus `greet_<id>` pages, `petslike_core.c:954-966`, example page `mcl-hq/.../greet_pip/.../page_1/event.ir.pdl:5`. | Huum pages whose lines are the new `chat.pdl` rows, not the pet joke lines. |
| An idle remark | Clock path `net_say_all`, `petslike_core.c:1811-1822`. | A huum opt-in file and a small op that reads `chat.pdl` kind `idle`. |
| A spoken line | `voice_say.c:27-44` and `KMAP` at `voices.pdl:20`. | Point the voice key at `huum-<id>` in `voices.kmap`. |
| A ledger row | Pets write `STEP` and `MEET` (`petslike_core.c:1151`, `:956`) and chat text (`:748`). `SAY` is `voice_say.c:41`. Huum already writes `TICK` and `SKATE` (`huum_people_op.c:12`). | A `MEET` or `SAY` row on the huum ledger if the owner wants chat in that ledger. Do not invent a second state file. |
| Cooldown | Pair gap 25 s (`:955`), page gap 6 s (`:962`), voice gap 2.5 s (`:840` and `:961`), play lock (`voice_say.c:44`). | Reuse those numbers. Do not add a second chatter. |

NOT FOUND after search: a pet dwell timer; a huum `pet_say` clock row; the words "Tier 0" under `17.ai`.
