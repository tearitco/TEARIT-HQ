# races (book) / kang (page): a copy job from a friend's HTML racing game (2026-12-24)
Plan, reuse map, milestones and todo: `16.game/RACES-KANG-FROM-RIVA-HTML-PLAN-2026-12-24.md` in the HQ-IQ-BOOK.

- `data/cars.pdl`, `data/events.pdl`: the friend's five cars and five events as rows (READ from his source; his code is NOT in this repo).
- `data/kang_track.pdl`: the track as control points. **The desk's `map.txt`, `cells.txt`, `events.txt` and `route.pdl` are PROJECTIONS of it** (not committed; regenerate):
  `gcc -std=gnu11 -O2 -o ops/+x/race_track_op.+x ops/race_track_op.c -lm`, then `ops/+x/race_track_op.+x data/kang_track.pdl races-pchq/pieces/system/maps/races/kang`.
- The desk's sky is a copy of Charleston's: `cp ../chs/chs-pchq/pieces/system/maps/chs/board/parallax.rgba races-pchq/pieces/system/maps/races/kang/` (2.6 MB, not committed again).
- Open it: a new LyfeDesk editor window, then `CONFIRM_START_MAP:races` and `CONFIRM_SET_DESK:kang` (see skill `board-fast-driving` section 10).
- Limits found by running it: the engine rejects boards over 512 x 512 cells.
- Status: M0 only (a road, a car on the grid, a minimap). Nothing drives yet.
