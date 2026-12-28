# Desk Street Raider: known differences from the classic (2026-12-28)

A working list. It holds what is known to differ; it is not proof that nothing else does.

## Missing
| # | Difference | How known |
|---|---|---|
| 1 | 26 companies; the classic has many more | watched |
| 2 | Amounts are preset steps (1 lot, 10 lots, a quarter, half, all); the classic lets you type them | watched |
| 4 | Companies do not hedge with commodities | help file, code |
| 5 | Of the taxes on capital only wealth and corporate shares are in, with our rule for when they come. Missing: carbon, oil windfall, holding company and health care (watched in one game: carbon 5%, holding 4%, health 5%; their tax bases need companies with industries) | watched |

## Our own numbers, where the classic's are unknown
- How prices move, credit ratings, chief executive pay.
- Rumor and lawsuit damage; how far a big order pushes the price. Watched: one rumor took a price down about 6%, a second one at once was refused, and a lawsuit asks for fees of 100 to 500 M that the other side roughly matches. The one-month wait and the lawsuit win size are ours.
- How fast stored grain spoils.
- Taxable liquidation pays full book value, so a company bought under book can be liquidated at a profit.
- A bank earned about 64% a year in one played route. That looks high and is not checked.

## Not yet watched in the running classic
- The new game and startup screens.
- Most of the newer desk behaviour: order sizes, game end, High Score.
- The turn that ends by itself after two and a half quarters with no transaction.

## Testing
- Button sweep: every button from each prepared state.
- 292 written cases.
- Random games (2026-12-28): 64 games, about 24,000 to 38,000 moves. Checks: no crash, no negative balances, no order that creates money. Found one bug (extraordinary dividend), fixed.
