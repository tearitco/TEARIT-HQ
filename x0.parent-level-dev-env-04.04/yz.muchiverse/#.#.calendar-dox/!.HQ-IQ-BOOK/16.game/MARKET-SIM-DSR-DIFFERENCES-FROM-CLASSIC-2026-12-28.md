# Desk Street Raider: known differences from the classic (2026-12-28)

A working list. It holds what is known to differ; it is not proof that nothing else does.

## Missing
| # | Difference | How known |
|---|---|---|
| 1 | 66 companies; the classic has many more | watched |
| 2 | Typed orders are one box per screen (ours); the classic asks in its own dialog | watched |
| 4 | Company hedging exists with our own sizes; uncontrolled companies hedge only in a Custom economy | help file, code |
| 5 | Taxes on capital: wealth, shares, carbon and holding company are in, at level 4 only, with our rule for when. Oil windfall and health care are not (no oil, drug or care companies). Our small-company exemption is 100.00, not 10 M | watched, help file |
| 6 | Industry demand and capacity: built with our growth rate (4% a year). No marketing spend, so no marketing or capacity columns | code, run |
| 7 | The chart window is built from one written note (own window, monthly high-low bars, five years, price now, CLOSE). Its colours, size, axis numbers and close marks are ours: NOT yet compared with the classic on screen | 16.game rules note |
| 8 | No Industry Group list on the desk. The Stock Symbol box has its Go button under it, not beside it (the shared renderer makes a button beside a text box an 18 pixel square). Line of Credit is yours; whose the classic shows is not checked | pictures of the desk |
| 9 | The index, rates, GDP, commodities and Net worth open a five-year chart when clicked (built 2026-12-29). The window names are the classic's own text; "Prime Rate", the line drawing, colours and one value a month are ours, NOT compared on screen. No index splitting at 90,000 or 1,000 | game text, pictures of the desk |
| 10 | No Currency setting | help file |
| 11 | Borrow and Repay Loan also sit on the desk; the classic keeps them under Misc. Menu | pictures |
| 12 | "Watch List" and "Streaming Stock Quotes" are worded and laid out our way | pictures |
| 13 | File menu has no greyed-out rows or separators; the Companies menu is ours | pictures |
| 14 | A click was reported as missed three times in about 310, and every one worked when clicked again. The third had in fact been taken and only the test tool read the window too early; the first two are not explained | click test |
| 15 | At the bigger size the company name touches the Symbol box and the second line of ticker prices is cut. The small size is fine | pictures of the desk |

Fixed on 2026-12-28 and wrongly absent from this list before: the top menus did not drop down, menus and reports replaced the headlines
instead of opening a window, and Select Player opened a menu instead of switching. The owner found the first two by clicking. Cause and
the new rule are in the skill `dsr-test-coverage`.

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
