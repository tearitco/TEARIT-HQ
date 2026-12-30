# Desk Street Raider: several people at one desk (2026-12-29)

The classic is played by 2 to 5 players on one computer, any number of them people, who take turns at the same screen. DSR now does the same. There is no play over a network, and the classic has none either as far as its text shows.

## How to play it
1. Game Options, New Game Setup. **People** steps through 1 to 5, or type the number. People and computer players together are at most 5.
2. **Player names**: 5 to 20 characters each. The same name twice is refused (ours).
3. Start. Before each turn a window says whose turn it is; nothing can be traded until OK is pressed, so hand over the seat first.
4. End Turn, or the last transaction, passes the desk to the next player who is still in the game.
5. A player who is broke is out and the others play on. When all are broke the game is over.
6. At the end, type a player's number in the symbol box and press Go to see how that player finished. During the game that is refused.

## What belongs to a player and what to the table
| Each player's own | Shared |
|---|---|
| Cash, debt, bank, stock, shorts, bonds, goods, options, futures, advances | Companies, their books, prices, rates, the calendar |
| Taxes paid, prepaid and owed, losses carried forward | Computer players |
| Who is chief executive (one per company) | Bids, court cases about a company |
| Quotes list, chosen company, settings, AutoPilot, news | High score list (every survivor is entered) |

## Moves against each other
- **Control**: 20% and more than anyone else. Another player's stock counts against yours; holders and control are shown by name, holdings of a rival are not.
- **Call In Loan** (Other Trans, with a bank you control active): 1 to 50% of what a player owes that bank. Cash goes first, then holdings are sold, the largest first, as in a margin call. "50%, and all company loans" also calls the loans of that player's companies at all your banks, except those rated BBB or better.
- **Freeze Loans**: that player gets no new credit from this bank. Changing banks gets round it, and it ends when no rival controls the bank.
- **Recall Advance** on a company you took over, when a rival lent it money: asks how much to repay to that rival.
- A greenmail offer is refused by a human holder automatically: people cannot be forced to sell.

From the classic's help: the 1 to 50% range, all loans of the targeted player, the BBB limit for companies, freezing. OURS: what is sold first, that a freeze ends with control, names must differ, the exact words.

## In the ledger
`HUMANS|n|names` is the last row a new game writes; without it the game is for one person and reads exactly as before. `TURN|n` passes the desk. New rows: `PCALL|bank|player|percent|all`, `PFRZ|bank|player|1`, `PADV|company|player|cents`.
Code: `ops/dsr_seats.h` (who sits, swapping the books in and out), `ops/dsr_people.h` (the month for those not sitting, passing the desk, moves between players). Anything that is one player's own must be in the `DSR_MINE` or company list of `dsr_seats.h`, or it leaks to the next player.
Trap: `dsr_load` keeps the absent players in a pool of four. A pointer into them is stale after four more loads.

## The rule for month work
Everything that happens to a player at a moment of the month happens to every player at the SAME moment, before prices or rates move on. Settling absent players afterwards gives them the new prime rate and the new prices: nine such mistakes were found by the fairness test below.

## How it was tested
All on windell, 2026-12-29.

| Test | Result |
|---|---|
| Old one-player games replayed (they must not change) | 131 of 131 the same |
| Fairness: the same games with a second person sitting down whenever time passes | 130 of 131 the same to the cent. The other uses the old `LIQUIDATE` row, which new games never write and which is refused with several people |
| Harness cases | 1,550 of 1,550, 7 of the cases with several people |
| Every action in 56 game states (`dsr_sweep_op`), 6 states with several people | 45,521 presses, none bad |
| Random games, 2 to 5 people | about 150 general ones (made just before calls and freezes began to use a transaction), then 301 full of moves between players on the final version (28 loan calls, 20 freezes, 95 advances repaid): no rule broken |
| Mouse, new windows | People, names, start, OK, End Turn, a trade behind the notice (refused), call, freeze: all worked |

Not tested: a long game by real people; five names in the longest reports at the big size.

## Not built
- Playing over a network, and hiding the screen while the seat changes: the next player's desk can be seen behind the turn window.
- Difficulty per player.
- Unknown: whether the classic lets two companies hold stock in each other. Ours does, as companies may in real life.
