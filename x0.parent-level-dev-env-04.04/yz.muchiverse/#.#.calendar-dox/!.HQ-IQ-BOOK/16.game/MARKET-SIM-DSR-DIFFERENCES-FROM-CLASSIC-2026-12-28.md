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
| 9 | The stock index splits 5 for 1 above 90,000 as in the classic (built 2026-12-29; this row said it was missing until 2026-12-30). OURS: the classic reverse splits under 1,000; ours starts at 1,000, so it does that only after the index has been above 2,000, or under 200 | game text; watched, 89,900 became 17,595 |
| 10 | Currency (Settings) changes the name of the money, not the amounts, and holds from the next new game | game text |
| 13 | File has no greyed-out rows. Game Options holds our own choices in place of the classic's links to its publisher | pictures |
| 14 | A click is now and then reported as missed by the click test: TRADE on the gold chart once in 245 on 2026-12-29, and it worked on three retries. Not explained | click test |
| 16 | Line of Credit follows the active entity. A company you control borrows and repays its own bank loan since 2026-12-29; how much it may owe is our rule | watched |
| 17 | A startup asks for its country, and a bankruptcy or a finished game ends with an assessment (2026-12-29). Ours: the list of 15 countries, every listed company being a United States one, and the words. The country only matters for the Corporate Shares Tax and the Carbon Tax; the classic names a second country for the shares tax that we have not seen | pictures 33 to 39, 63 to 65, help text |
| 18 | Diagram of Holdings is drawn like the picture (2026-12-29), in one big window. Ours: more rows than one, "+N MORE" when they do not fit, and the words for a company that owns nothing. With the player active it still shows the last picked company; what the classic shows then was not watched | picture 69 |
| 19 | Reports turn pages; the classic scrolls. A company is picked with the symbol button at the left, not by clicking the line | pictures 13, 22, 71 |
| 20 | Notes, news and commentary are our own shorter words. There are no investment management contracts, so Who Owns What leaves that choice out | game text |
| 21 | Each menu window has the classic's colour only in the Classic look; the other looks stay quiet on purpose | pictures |
| 22 | A company you control buys and sells options, futures and goods with its own cash (2026-12-29, `dsr_cotr.h`). The limits were never watched in the classic, so they are OURS: options at the market strike for 1, 3, 6 or 12 months on a tenth of the target at most, futures worth up to half its net worth with a tenth of that in cash, no index futures, no corporate or government bonds. Banks, insurers and funds do not trade these | help notes, code |
| 23 | Several people play at one desk since 2026-12-29, 2 to 5 players in all, in turns (MARKET-SIM-DSR-SEVERAL-PLAYERS-2026-12-29). Ours: names must differ, what is sold first when a rival calls your loan, and that a freeze ends when the rival loses the bank. Unknown: whether the classic lets two companies hold stock in each other (ours does). Cash and length of a new game can be typed, within our limits | help file, game text |
| 24 | Reports leave out working capital, research credits, pre-tax margin and the cost of options a company sold; accrued tax is always 0, because companies here pay it monthly. Housing starts are shown but the formula is OURS and nothing acts on them | pictures, code |
| 25 | The merger ruling (sell assets or call it off), our rule: up to 15 points over the limit, assets sold at 95% of cost to the largest rival, 80% of the fees due if you refuse | game text has the ruling, not the numbers |
| 27 | Antitrust suits (2026-12-29, `dsr_suit.h`): an offer to settle, a trial later and rivals who sue a firm of yours past half an industry are from the help file. OURS: the claim (a tenth of the defendant's net worth, at most what the plaintiff is worth), the trial three months after filing, a one in twelve chance a month of being sued, two years between suits, and business assets sold for what cash does not cover. The ticker does not pause for the ruling | help file, code |
| 26 | (closed 2026-12-29) The Management buttons read Set Dividend Payout, Set Productivity Spending and Set Growth Rate | pictures |
| 30 | Earnings, dividends and prices (2026-12-30, rule 6, `dsr_earn.h` and `px_month6`; older games keep rule 4 or 5). The cause of our cheap stocks was not the price rule: nearly every company here earned 3.6% on net worth and none lost money. SEEN in 12 saved games, 900 to 1000 companies each: the middle company earns 5 to 16% on net worth, 7 to 32% lose money, a price is 10 to 30 times earnings and seldom far under 0.8 of net worth, 80 to 95% pay a dividend of about 1%. Ours now, 4 games of 32 to 40 years: middle 7 to 13%, 6 to 20% lose money, middle price 1.2 to 2.5 times net worth (classic 1.2 to 3.9), dividends 0.6 to 1.1%, prime rate 7.3 to 9.8% (classic, middle of each save, 7.5 to 10%). Five-year price histories compared: a company swings 11.7% a month (10 to 14%), over 12 months 1.48 times what unconnected months give (1.36 to 2.05), last year's worst fifth is higher a year later in 54% of cases (49%), the best fifth in 60% (58%). LEFT: stocks under 0.8 of net worth do 6 to 8% better than the rest over 8 months; in the one stretch of the classic that can be compared they did 4% worse. Return on net worth 8 months later is more alike here (0.80 against 0.56). Banks and insurers: row 33. OURS: all sizes, fitted to those figures; the credit rating lines and the analysts' rating, which now ask what a company is worth on its earnings; demand follows an industry's size | 13 saved games |
| 33 | Banks and insurers (2026-12-30, rule 7, `dsr_earn.h`; older games keep what they had). SEEN in 12 saved games, about 50 banks and 37 insurers each: the middle bank earns 6 to 47% on net worth, about 17 in most, and sells for 1.2 to 3.8 times it; the middle insurer earns 5 to 20% and sells for 0.9 to 3.8 times. Ours earned 2 to 7 and 4 to 10%, and their deposits never grew. Now, averaged over 4 games of 40 years: bank 17% and 2.5 times, insurer 10% and 2.0 times. OURS: how deposits and reserves follow net worth, the sizes, and that a bank or insurer begun at this desk has no such extra earnings. How large the classic's deposits are was not read | saved games |
| 31 | A merger at 30% over the price raised the net worth of the one who made it by 5.6% on average, at most 11.9%, on the same day, under the old prices. Not compared with the classic yet | robot players |
| 32 | Company bonds (2026-12-30, rule 5, `dsr_bonds.h`; older games keep what they had). Until now NO company here began with bonds; in 12 saved games of the classic 50 to 67% of the companies have them. Now as measured there: due 1 to 20 years ahead, coupons in steps of 0.05, a yield 1.5 to 6 points over the long government bond with 3.5 in the middle, no call while over ten years remain, a call price from 105 down to 101, face value paid on the day. Still OURS: 8 to 40% of net worth an issue, the steps of the call price, only ordinary companies begin with bonds, how often a new issue comes, and that a company nobody at the desk controls always pays (in the classic one can fail to). No premium or discount is spread over the years for tax: the difference is a gain or loss when paid | saved games, picture 27, help file, game text |
| 28 | Typed numbers (2026-12-29, `dsr_howmany.h`, skill `dsr-number-input`): a box to type in stands first wherever an amount is asked, with percent buttons under it. The percent buttons are OURS. Commas and a dollar sign are accepted. OURS: at most nine tenths of a company's business assets can be sold, people and reserves from 10 to 1000 percent. Shares and lots stop at 999,999,999 an order | owner's rule, game text |
| 29 | A company you control can hold government bonds and other companies' bonds (`dsr_cobond.h`), taxed as income, paid at par when called; not for banks and insurers. The limits are OURS | company portfolio in the pictures has a bond part |

Loans, checked in the game text on 2026-12-30: the classic does not ask Yes or No for a plain loan or repayment. It asks how much; with the sweep on it offers to turn that off; and it warns before a company pays the 2% early repayment penalty. The last one was missing here and is built.

Fixed on 2026-12-28 and wrongly absent from this list before: the top menus did not drop down, menus and reports replaced the headlines
instead of opening a window, and Select Player opened a menu instead of switching. The owner found the first two by clicking. Cause and
the new rule are in the skill `dsr-test-coverage`.

Built the same day, see MARKET-SIM-DSR-RUN-LEARNINGS-AND-GAP-BUILD-2026-12-28.md: world news, changing tax rates,
takeover bids, confirm before a price-moving trade, automatic splits, industry projection.

## Our own numbers, where the classic's are unknown
- Credit ratings, chief executive pay.
- Rumor and lawsuit damage; how far a big order pushes the price. Watched: one rumor took a price down about 6%, a second one at once was refused, and a lawsuit asks for fees of 100 to 500 M that the other side roughly matches. The one-month wait and the lawsuit win size are ours.
- How fast stored grain spoils.
- Taxable liquidation pays full book value, so a company bought under book can be liquidated at a profit.
- A bank earned about 64% a year in one played route. Checked on 2026-12-30: not out of line, the best tenth of the classic's banks earned 12 to 115% in 12 saved games.

## Not yet watched in the running classic
- The new game and startup screens.
- Most of the newer desk behaviour: order sizes, game end, High Score.
- The turn that ends by itself after two and a half quarters with no transaction.

## Built 2026-12-29 after the side by side check
Desk laid out box for box; report sheets with columns, PRINT and OK; commodity, futures, index futures and bond desks; four option menus;
startup steps; typed boxes with their range and a refusal in red; a margin call that asks before it sells (games begun from now on; an older
save keeps its old rule); bankruptcy notice and story; Who Owns What asks which kind first; menu colours, notes colours and button order from
the pictures; Management and Financing show only the player's own choices when the player is the active entity.

## Built 2026-12-29 after four independent audits (134 findings, 130 done, 4 part done)
Four fresh readers compared the game with the classic's pictures, help file and texts. The main changes:
- Money: bonds bring the company cash and cost it cash; extra dividends, LBOs, asset purchases and buybacks are paid from company cash or credit; the ways to make money from nothing are closed.
- New games start under rule 3. Older saves keep the rules they began with: 131 old games replay the same.
- Questions before the act: shorts, covers, bonds, offerings, dividends, spin-offs, lawsuits, rumors, swaps, futures and mergers ask how much and then Yes or No.
- The active entity acts: with a company you control on the desk, Buy Stock, Sell Stock, Merger, Greenmail and lawsuits are that company's.
- Antitrust also stops you gaining control of too much of an industry by buying or by exercising a call.
- Reports by section, My News in three groups, Select Corp. by letter or by typing, a ticker strip that moves.
- Found by looking at photographs only: Help hid lines past the sixth and showed 12 of its 20 topics; the merger review was cramped; Merger was missing from a controlled company's list.

## Found by robot players 2026-12-29
Robots that play through the real windows (`17.ai/ROBOT-PLAYERS-...`) found what 1,554 written checks had not: "Elect Me As CEO" and "Resign As CEO" were gone from Management (since commit 8ba9b0d81, the same day), and Management showed a merger box. Fixed. They also showed that cheap stocks almost always rose, which led to row 30.

## Testing
- 2026-12-30, version with rule 7 (banks and insurers): all 1582 checks in the written cases pass; 131 old games replay the same; the robot case passes (7 of 7) and 9 robot games of 3 years broke no rule; the button sweep pressed 47,528 buttons in 56 states, none bad (`tests/COVERAGE.pdl`); 249 mouse clicks (`tests/CLICKS.pdl`), 1 flagged, right as it is. Not run: Linux.
- 2026-12-30, version with rule 6 (earnings, dividends, prices): all 1580 checks in the written cases pass (2 older ones had old starting prices in them and now name rule 5); 131 old games replay the same; the robot case passes (7 of 7) and 9 robot games of 3 years broke no rule (played before the last change, which only lowered GDP growth and so interest rates); the button sweep pressed 47,340 buttons in 56 states, none bad (`tests/COVERAGE.pdl`); 249 mouse clicks (`tests/CLICKS.pdl`), 1 flagged, right as it is. Not run: Linux.
- 2026-12-30, version with company bonds that fall due, the loan warning and the search results as a sheet: all 1576 checks in the written cases pass; 131 old games replay the same; the robot case passes (7 of 7); the button sweep pressed 46,037 buttons in 56 states, none bad (`tests/COVERAGE.pdl`); 249 mouse clicks (`tests/CLICKS.pdl`), 2 flagged, both right as they are. After the sweep and the cases only help text and test lists changed. Not run: Linux.
- 2026-12-29 night, with the new prices: all 1557 checks in the written cases pass (16 of them on a second run, after the test copy got 40 missing company folders and a new check its missing argument); 131 old games replay the same; robots' games through real windows end in the same state as the same games played directly. The button sweep pressed 45,498 buttons in 56 states, none bad, on the build just before the last price adjustment (the pull on prices above 4 times book). The mouse click list was not rerun.
- 2026-12-29 evening, the version after 3008c6a1e: 1476 of 1476 checks in the written cases pass (1469 in the full run; the 7 of one new case were skipped there for want of its scratch folder and pass on their own); 131 old games replay the same. On 3008c6a1e itself: the button sweep pressed 40,167 buttons in 50 states, none bad; 236 mouse clicks (`tests/CLICKS.pdl`), 7 followed up and explained; 18 random games, 7,181 moves, and 796 random company trades, no bookkeeping rule broken. The sweep and the clicks were not rerun after the small fixes below.
- Found that evening by typing into the windows key by key, not by any check: a number typed but never entered was still in the box the next time, so 20 became 2020; and at the small size only four characters of the number could be seen. Found by a random reading of the reports: a bank had free cash 0.00 in its profile and 9.56 in Most Cash.
- 2026-12-29, last version of the day (typed boxes everywhere, Net Worth fix): 1468 of 1468 checks in the written cases pass; 131 old games replay the same; every window compared before and after the fix on full games, only the Net Worth line changed. The button sweep (50 states, 39,769 presses, none bad, `tests/COVERAGE.pdl`) was run on commit 8ba9b0d81, the version just before it. The mouse click list was not rerun.
- Net Worth on the desk showed the cash in games small enough to be shown in dollars, since the desk was first laid out: a text helper with four slots was used five times in one line. No check compared the balance sheet with itself; one does now.
- 2026-12-29, version with typed number boxes, company trades, company bonds and antitrust suits: 1413 of 1413 checks in the written cases pass; 131 old games replay the same. The button sweep (50 states, 39,880 presses, none bad) was run on the version BEFORE the typed boxes and company bonds; the mouse click list was not rerun on either. 24 random games and about 2,900 random company trades, books add up.
- 2026-12-29, 200 companies, country step and assessment: 33 states, 12,052 presses, none bad; 262 clicks, none failed; 751 checks in the written cases, all pass.
- 2026-12-29: 32 states, 11,286 presses, none bad; 245 clicks, one flagged (row 14); 728 checks in the written cases, all pass. The click run was made before the last layout changes (earnings buttons moved, report footer, Buy / Sell at the big size); Other Transactions and Buy / Sell were clicked again after the first two builds of them, the report footer was only photographed.
- Button sweep: every button from each prepared state.
- 505 written cases (2026-12-28 evening).
- After the gap build: every button from every state, 9,114 presses, none bad; 80 more random games, 12,000 moves, nothing found.
- Random games (2026-12-28): 64 games, about 24,000 to 38,000 moves. Checks: no crash, no negative balances, no order that creates money. Found one bug (extraordinary dividend), fixed.
