# Chimochio (in-house app skeleton, 2026-12-15)

Playable board game on tsots-alpha map071 (classic board4 plys, 42x52).
Design: HQ-IQ-BOOK `16.game/CHIMOCHIO-PLAYABILITY-DESIGN-DRAFT-2026-12-15.md`
(+ section 12 owner decisions). Questions video: XO DEC-15
`1.chimochio-playability-questions-2026-12-15`.

Rules shape (house D92): every mechanic = one op in `ops/`, called by a
page in `events/`, numbers only in `rules.pdl` (TO-TEST proposals until
the owner tunes them by playing). State = append-only ledger only.

Observed armies (map071 events, quadrant split x=21/y=26, unit filter
People/Actor/Monster/Evil/$BigMonster/Vehicle): NW 21 units (7 props),
NE 19 (10), SW 13 (10), SE 23 (11). SW is weak on paper - known issue,
balance by RULE rows (terrain/prop bonuses) or spawn subset for slice 1.
Height/extrusion is render-only (owner 2026-12-15).

Movement legality (2026-12-15 fix, owner caught units walking off the
playing floor): a target/pass tile must exist in cells.txt (token != "0,0")
in addition to not being a map.txt W wall. Floorless "0,0" tiles are the
painted black void (374 tiles; 25 original spawns sit on them, mostly the
east wing - those units may walk OFF onto floor but never back onto void).
`chim_move_op` refuses VOID; `chim_board_op` prints FLOORLESS count.

## One game, two programs (JB, 2026-12-30)
This desktop version and the web page `&.hq-apps/tearit-web/docs/soulpen.html` are the same game. Before changing a rule or control, read skill `.claude/skills/one-game-two-programs/SKILL.md`.
