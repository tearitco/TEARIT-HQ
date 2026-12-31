**Similarity: about 29% for the classic board game, 25% for all of Secrets** (strictly the same: 6% / 5%). Full table: `chimochio-vs-secrets.html`.
Count: same=1, different=0.5, missing=0, per mechanic usable in a match. Classic 3/22/24 of 49; all 3/22/30 of 55. A rough size: I chose the rows.
Gap 1: the 2-action limit stops only moves; after 2 moves, capture, skill and defend still work (scratch run).
Gap 2: no damage or death: capture removes a piece outright, and a unit at minus 40 hp still moves in the desktop game.
Gap 3: no conversion to your side and no king-and-queen victory; the desktop menu has no diplomacy row.
Gap 4: no economy in a match (money, salary, tax, banker, shop, lawsuits); several ops exist but nothing calls them.
Gap 5: no one-player game against the computer, and no 1-100 difficulty.
Proof: 7 Chimochio harness cases, 142 passed, 0 failed; they do not cover skills, diplomacy, chests or night. Nothing was opened on screen; no code changed.
The zip and tar have no event/data JSON; I used the repo's Map071.json. design-bible.md never used it, so it misses the win, money, attack and hunger rules.
