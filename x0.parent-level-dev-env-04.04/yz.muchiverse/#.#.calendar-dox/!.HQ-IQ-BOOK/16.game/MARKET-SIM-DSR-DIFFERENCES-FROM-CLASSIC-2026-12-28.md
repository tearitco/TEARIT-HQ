# Desk Street Raider: known differences from the classic (2026-12-28)

A working list. It holds what is known to differ; it is not proof that nothing else does.

## Missing
| # | Difference | How known |
|---|---|---|
| 1 | 66 companies; the classic has many more | watched |
| 2 | Typed amounts work in the menus with an Amount button, not in Buy, Sell, Borrow or Repay | watched |
| 4 | Company hedging exists with our own sizes; uncontrolled companies hedge only in a Custom economy | help file, code |
| 5 | Of the taxes on capital only wealth and corporate shares are in, with our rule for when they come. Missing: carbon, oil windfall, holding company and health care (watched in one game: carbon 5%, holding 4%, health 5%; their tax bases need companies with industries) | watched |
| 6 | No industry demand and capacity model, so no marketing or capacity figures | code, run |

Built the same day, see MARKET-SIM-DSR-RUN-LEARNINGS-AND-GAP-BUILD-2026-12-28.md: world news, changing tax rates,
takeover bids, confirm before a price-moving trade, automatic splits, industry projection.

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
- 505 written cases (2026-12-28 evening).
- After the gap build: every button from every state, 9,114 presses, none bad; 80 more random games, 12,000 moves, nothing found.
- Random games (2026-12-28): 64 games, about 24,000 to 38,000 moves. Checks: no crash, no negative balances, no order that creates money. Found one bug (extraordinary dividend), fixed.
