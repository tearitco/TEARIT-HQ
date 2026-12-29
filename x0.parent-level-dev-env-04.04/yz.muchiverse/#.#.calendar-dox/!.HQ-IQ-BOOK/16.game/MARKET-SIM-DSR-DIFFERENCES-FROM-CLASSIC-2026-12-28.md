# Desk Street Raider: known differences from the classic (2026-12-28)

A working list. It holds what is known to differ; it is not proof that nothing else does.

## Missing
| # | Difference | How known |
|---|---|---|
| 1 | 200 companies in 20 industries since 2026-12-29 (Game Options still offers the first 66, 26, 5, 2 or 1); the classic has over 1000 in many more industries. Ours: every name and figure | watched, game text |
| 2 | Many typed boxes sit inside our menus; the classic asks in its own dialog. Dividend, productivity, growth, ticker speed and the startup steps have their own small window like the classic (2026-12-29) | watched, pictures |
| 4 | Company hedging exists with our own sizes; uncontrolled companies hedge only in a Custom economy | help file, code |
| 5 | Taxes on capital are at level 4 only, with our rule for when. Oil windfall follows crude as the help says (none at 80 or below, full at 200); its full rate of 10%, when the 5% health care tax comes and the exemption of 100.00 (not 10 M) are ours. A game without oil or drug companies has neither tax | watched, help file |
| 6 | Industry demand and capacity: built with our growth rate (4% a year). No marketing spend, so no marketing or capacity columns | code, run |
| 7 | Charts are drawn like the running classic (2026-12-29): grey bars, close marks, red scale boxes from 0, year ticks, yellow price on black, TRADE straight to that one good, to stock index futures or to the bond desk. Still ours: K, M and B on big numbers, one value a month for a figure, no TRADE on the prime rate (the classic has one; where it leads was not watched), and the Night, Paper and Soft looks | watched, pictures 80 to 89 |
| 8 | The Industry Group list leaves out the classic's first row "SELECT INDUSTRY" and has 10 groups; the classic has many more | watched, picture 90 |
| 9 | No index splitting at 90,000 or 1,000 | game text; watched, 89,900 became 17,595 |
| 10 | Currency (Settings) changes the name of the money, not the amounts, and holds from the next new game | game text |
| 13 | File has no greyed-out rows. Game Options holds our own choices in place of the classic's links to its publisher | pictures |
| 14 | A click is now and then reported as missed by the click test: TRADE on the gold chart once in 245 on 2026-12-29, and it worked on three retries. Not explained | click test |
| 15 | At the bigger size the company name touches the Symbol box and the second line of ticker prices is cut. The small size is fine | pictures of the desk |
| 16 | Line of Credit follows the active entity. For a company it is our rule, shown only: a company cannot borrow on it yet | watched |
| 17 | A startup asks for its country, and a bankruptcy or a finished game ends with an assessment (2026-12-29). Ours: the list of 15 countries, every listed company being a United States one, and the words. The country only matters for the Corporate Shares Tax and the Carbon Tax; the classic names a second country for the shares tax that we have not seen | pictures 33 to 39, 63 to 65, help text |
| 18 | Diagram of Holdings is drawn like the picture (2026-12-29), in one big window. Ours: more rows than one, "+N MORE" when they do not fit, and the words for a company that owns nothing. With the player active it still shows the last picked company; what the classic shows then was not watched | picture 69 |
| 19 | Reports turn pages; the classic scrolls. A company is picked with the symbol button at the left, not by clicking the line | pictures 13, 22, 71 |
| 20 | Notes, news and commentary are our own shorter words. There are no investment management contracts, so Who Owns What leaves that choice out | game text |
| 21 | Each menu window has the classic's colour only in the Classic look; the other looks stay quiet on purpose | pictures |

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

## Built 2026-12-29 after the side by side check
Desk laid out box for box; report sheets with columns, PRINT and OK; commodity, futures, index futures and bond desks; four option menus;
startup steps; typed boxes with their range and a refusal in red; a margin call that asks before it sells (games begun from now on; an older
save keeps its old rule); bankruptcy notice and story; Who Owns What asks which kind first; menu colours, notes colours and button order from
the pictures; Management and Financing show only the player's own choices when the player is the active entity.

## Testing
- 2026-12-29, 200 companies, country step and assessment: 33 states, 12,052 presses, none bad; 262 clicks, none failed; 751 checks in the written cases, all pass.
- 2026-12-29: 32 states, 11,286 presses, none bad; 245 clicks, one flagged (row 14); 728 checks in the written cases, all pass. The click run was made before the last layout changes (earnings buttons moved, report footer, Buy / Sell at the big size); Other Transactions and Buy / Sell were clicked again after the first two builds of them, the report footer was only photographed.
- Button sweep: every button from each prepared state.
- 505 written cases (2026-12-28 evening).
- After the gap build: every button from every state, 9,114 presses, none bad; 80 more random games, 12,000 moves, nothing found.
- Random games (2026-12-28): 64 games, about 24,000 to 38,000 moves. Checks: no crash, no negative balances, no order that creates money. Found one bug (extraordinary dividend), fixed.
