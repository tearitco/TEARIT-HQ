---
name: robot-players
description: Use before testing any house game by hand, and whenever a game (Desk Street Raider first) changed. Runs the house's fake players against the game or through its real window, reads what they found, and says how to improve, drop or add one.
---

# Robot players

Owner's rule (2026-12-29): use the robots for tests from now on. Do not spend tokens driving a game by hand for what a robot can do.
Full text: `17.ai/ROBOT-PLAYERS-FAKE-TESTERS-FOR-ANY-HOUSE-GAME-2026-12-29.md` in the HQ-IQ book.

## After every change to the market desk
1. Build: `ops/build_dsr_manager.sh` (on Windows: `gcc -std=gnu11 -O2 -o ops/+x/dsr_player_op.exe ops/dsr_player_op.c -lm`).
2. League, several at once with different seeds and scratch folders, each under a minute:
   `dsr_player_op league <dsr> <scratch> <log> <seed> 3 36 0 dice,bargain,trader,builder,raider`, then `saver,bargain,bear,gambler,raider`.
3. Read, in this order: `rules broken`, `WHY` rows (refused although listed as legal), `STUCK`, `GAIN` (free money), then the growth table.
4. Relay: a test house, never the owner's desk. `relay` and `league` with the same seed and robot must print the same `digest`.
   `NOT ON SCREEN` = the chain misses a menu step, or the button is missing from the desk. Check the reference game's menu before deciding which.
5. Harness case: `robot_players`.
6. Prices changed: `market <dsr> <scratch> <log> 5 4 120 0 nobody` (5 seconds) and compare with the numbers at the top of `dsr_prices.h`.
7. A chain is the whole path from the main window, every menu included. Check a new chain with `relay` once; `league` cannot tell.

## Rules
- Only facts a player can read, only buttons a player can press.
- Never tune on one set of games and report that number. Report the other set.
- Do not make a robot win by changing the game. A surprising result is first a question about the game: compare with the reference.
- A weight cannot forbid: a big enough fact beats -400. Use -5000 to mean never.
- A new kind of move: one line in `dsr_player_legal.h`, one `CHAIN` in `players.pdl` with every menu a person opens, a weight in one robot.
