---
name: controls-checklist
description: Use BEFORE building on any game's controls (a new game, a vehicle, a film, a build tool) and whenever you needed a control, camera view or tool that was not written down. The house CONTROLS CHECKLIST (93 checks: camera POVs, hero walk/jump/climb/fly/swim, dig, every vehicle, xelector, build-level place/select/scale/copy/delete on entities, items, land and planets, feel numbers), the op that reports and gates it, the evidence rule, and the WISHLIST of tools to build next.
---

# The controls checklist (owner 2026-12-22: "so that is never the bottleneck ... keep building on it")

**Why it exists.** On 2026-12-22 a film took over 100 tool calls because the first-person camera numbers, the cam_home trap and the photo lag were not written anywhere. Every control a person needs (look, walk, jump, climb, fly, swim, dig, drive, select, build) is a CHECK row. We pay for tokens (see skill `game-film-pov-and-tools` section 5): discovering a control once and writing it down is paid once; rediscovering it is paid every session.

## Files (all in `44.xyz.01.00/&.widgits/controls-check/`)
- `controls.pdl`: the checklist. `CHECK | id | group | what | how (real keys or verbs) | expect (measurable) | case`. Groups: camera, hero, motion (animated jump, climb, fly, swim, fall, ride), dig, vehicle (car, moto, rocket, plane, boat), xelector (the meta entity), build (place, select, move, scale, rotate, copy, delete, undo on entities, items, land, planets), feel (latency, repeat, speeds, HUD truth, sound, CPU), window.
- `evidence.txt`: append-only `EVID | unix | id | PASS|FAIL|BLOCKED | actor | note | artifact`. **Status is derived: the last row of an id wins; no row = UNKNOWN.** Nothing is ever typed into controls.pdl as "done".
- `wishlist.txt`: append-only `WISH | unix | actor | tool or check wished for | what not having it cost`, and `DONE | ... | where it lives`. Add a row the moment you wish you had something; review the open wishes at the start of a session and build the ones with the highest cost first.

## The op: `controls_check_op` (`&.widgits/_shared-lib/ops/`, free-worker draft judged by `cc_judge`; harness case `controls_check`)
`controls_check_op controls.pdl evidence.txt report [group]` | `next [group]` (FAIL first, then UNKNOWN, then BLOCKED, with the HOW) | `evidence <id> PASS|FAIL|BLOCKED <actor> <note> [artifact]` | `gate <group>...` (exit 1 unless every check of the groups is PASS) | `lint controls.pdl`.
If the op is not built yet in your checkout (`ls &.widgits/_shared-lib/ops/+x/controls_check_op.+x`), the data files still work: `grep '^CHECK' controls.pdl`.

## The rules
1. **Before you build on a control group, run `gate <group>`.** A red gate is the first job, not a footnote. A new game, film or vehicle needs groups camera, hero and feel at least; a build tool needs build and xelector.
2. **A PASS needs an artifact:** a photo you opened (name the cell each figure stands on), a harness case, or a state file; and a measurable `expect` (a number, a changed row), never "looks fine".
3. **Every film shows first person AND top-down** (check ids `camera.fp.floor`, `camera.topdown.shot`, `window.pov.proof`).
4. **Grow it.** Need a control that has no row? Add the row (never delete one; edit its text and add evidence) and add a WISH if a tool would have saved you. The owner wants the animated-motion group (jump, climb, fly, dig, swim), all vehicles, the xelector, and the build level (place, select, scale, copy, delete) fully proven so the "feel of 3D control" is known before more features.
5. Offload judge-able tool drafts to the free workers (skill `cline-free-worker`, `reusable-tools-and-swarm`) and register tools in the framework (`game-film-pov-and-tools` section 4: tool_log, tool_score, bank-work entry, token estimate).

## State on 2026-12-22 (honest)
Every row is UNKNOWN except what has an evidence row: nothing was recorded yet. Known by experiment today (needs evidence rows with artifacts): Doom first person at level 4, yaw 0 shows the room (photo `0.claude-first-person-in-the-hangar-level4-yaw0-key-and-imp.png`, XO dec-22); the top-down shot `shot 11 69 180 -75 0 0 4 4` works. Jump, climb, fly, swim, dig-down and the build tools have NOT been exercised by me in this session: they are listed to be run, not claimed.

- **Wishlist rule (owner 2026-12-23): build a wish NOW when it relates to what you or the swarm are doing; only unrelated wishes wait.** Example: filming Doom exposed the hidden-camera confusion, so the `camera_entity_piece` wish (a visible camera folder with data, target = the ledger actor) is built in the same block as the film.
