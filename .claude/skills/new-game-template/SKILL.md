---
name: new-game-template
description: Use FIRST when asked to make a new game, level, dungeon, shop or game screen (JB 2026-12-31: keep game templates in an easy place). Points to the house game generator and the rules.
---
# Start every new game here
1. Generator: `44.xyz.01.00/&.widgits/_shared-lib/harness/ops/game_new_op.c` (header = usage): `game_new_op <house> new <name> --title T --kind ledger|realtime|editor`. Case `game_new`. Try it in a scratch house.
2. Guide: HQ-IQ-BOOK `16.game/GAME-FOUNDATION-GENERATOR-HOW-TO-AGENT-GUIDE-2026-11-09.md`.
3. Rules: every mechanic is an op called by event pages, numbers in RULE rows (skill game-mechanics-are-events); state is a ledger; one harness case per rule.
4. Reuse before building: RPG Maker data and art already in the house (enemies, items, skills, level curves).
