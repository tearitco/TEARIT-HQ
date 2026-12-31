# DSR desk: what works, button by button

Living document, started 2026-12-24. The reference game's own buttons are in [the catalog](MARKET-SIM-BUTTONS-AND-MENUS-CATALOG-2026-12-24.md). Numbers are the nav numbers on the desk. Checked on Windows only.

## Works
| Nav | Button | What it does here | Difference from the reference |
|---|---|---|---|
| 1, 2 | New game, Companies | Starts over with 1, 2, 5 or all 10 companies | Much simpler setup |
| 4 | Settings: speed | Steps ticker speed 1, 10, 25, 50, 75, 100 | Reference types any number in a box |
| 5 | Help | Four lines in the news box | Reference opens a menu |
| 6 | TICKER ON/OFF | Days pass only while on, 30 to a month. Speed 1 is 4 s a day, 100 about 7 days a second (our own rates) | Reference rates are slower at the top |
| 9, 34 | Select Corp., watch Select | Change the company | Reference lists to pick from |
| 12 | General | Companies ranked by price against book, in the news box | Reference opens a research menu |
| 13 | Buy Stock | One lot of 100 at the current price, 1% fee | Reference asks percent and confirms |
| 14 | Sell Stock | Lists your holdings with percent up or down; press one to switch to it, then Sell 100. jb uses this to check companies | Reference asks percent, warns about tax |
| Quick Search | all nine | Each answers. Futures and options say you have none; Recall Search repeats the General ranking. A report stays open and follows the company you switch to | |
| 15 | Buy or Sell | Opens a list in the news box: crude, gold, silver, wheat, corn, long and short government bonds, buy or sell one lot, 1% fee. Press 15 again to close. While open, later nav numbers move down the list | Reference opens separate desks with futures, options and short selling |
| 16 | Management | List in the news box: Elect Me As CEO, Resign, Set Dividend Payout (0, 25, 50, 75%), Set Productivity Spending (0 to 3), Set Growth Rate (0, 5, 10, 20%). Needs more than half the shares | Reference also has restructure, antitrust suit, autopilot |
| 31, 32 | My Corporations | Your share against the public; companies you control and dividends received. (Numbers shown with no list open) | No rival holders yet |
| 19, 20 | Borrow, Repay Loan | A fixed step, up to your net worth | Reference has a banking menu |
| 21 | END TURN | Jumps a month | Computer players do not act here |
| 24, 27, 30 | Research Report, Financial Profile, Earnings Report | Text in the news box; press again to close. Earnings means book value added per month | Reference opens windows with a full balance sheet |
| 25 | List Portfolio | Holdings, value and gain | Same idea |
| 33, 36 | Watch Add or Delete, Clear | Manage the quote list | |
| 37 | Smaller / Bigger | Two desk sizes | Ours only |

## Prices
Each day every price shakes a little (a fifth of the monthly noise). Each month it drifts toward 1.1 times book, shakes, may jump, and loan interest is charged. END TURN skips the daily shaking. (Games begun since 2026-12-29 move their prices another way, see `dsr_prices.h` and row 30 of MARKET-SIM-DSR-DIFFERENCES-FROM-CLASSIC-2026-12-28.md.)

Bonds pay interest each month (long 7% a year, short 5%). Commodity and bond prices are our own starting figures.

## Ownership and management (our own rules)
Each company has 1000 shares, traded 100 at a time. More than half is control. Selling below that ends your term. As chief executive you are paid 0.1% of book value times shares each month. Dividends come out of the month's earnings. Productivity spending costs book value now and raises earnings later. A higher growth target adds earnings but one month in ten an expansion fails.

## Says "not built yet"
Game Options, Select Player, My News, Select (company), Entity Info, Financing, Other Trans, Misc Menu, Chart, List Shareholders, Fill.

## Next
1. Futures, options, short selling and corporate bonds.
2. Change Managers, rival shareholders.
3. Company financing: public and private offerings.

# Status on 2026-12-25 (this section replaces the older table where they differ)
Branch `opencode-win32`, harness `dsr_market` 59 of 59.

| Area | Works | Not built |
|---|---|---|
| Trading | Buy, Sell Stock list with percent up or down, Buy or Sell goods and bonds, Borrow, Repay | futures, options, short selling, corporate bonds |
| Management | CEO (one company), dividend per share, productivity 0-30%, growth -10 to 60%, Restructure, Change Managers | Antitrust Suit, AutoPilot, Legal |
| Financing | Start Up New Corp., Capital Contribution, private and public offering, Extraordinary Dividend, Taxable Liquidation, bond-call and spin-off refusals | issuing bonds, tax-free liquidation, choices in startup |
| Other Trans | Decrease and Increase earnings (reserve) | lawsuit, rumors, call/put exercise, change bank, swaps, for sale items |
| Information | all nine quick searches, My News, Entity Info, Select Player, Game Options, Help, watch list | Misc Menu, Chart, Fill, Select company |
| Play | ticker with speed, END TURN, new game size | transactions per turn and computer players |

Seen on screen: Financing, Other Trans, startup, private offering, Entity Info. Not seen: My News, Select Player,
Game Options, liquidation, Restructure and Change Managers buttons.

## Next sprint, in order
1. Transactions per turn (5 seen), then the computer players' moves.
2. Issue bonds, antitrust, lawsuit, rumors.
3. Futures, options, short selling.
4. Later: governments, crime and lawsuits, wars, the richer simulation.

## Turns and computer players (built 2026-12-25)
Five transactions a turn (`MOVES` in companies.pdl, 0 = no limit); the last one, or END TURN, ends it. A refused move
costs nothing. Two computer players (`BOTS`) then act, with our own simple rule: sell a lot priced a fifth above book,
buy a lot of the cheapest company at or below book. Their shares count against what you can buy. Liquidation pays them.
Correction: a turn is NOT a month (see the time rules below). Differences from the real game: their strategy is ours, and they do not take control or
borrow. Harness 63/63; seen on screen. This finishes item 1 of the sprint order.

## Time now comes from the house clock (2026-12-25)
The desk reuses `lc_clock` (`&.widgits/livedesk-clock`, design in `08-roadmap/design-docs/CLOCK-AS-THE-PLAY-SPINE-DESIGN.md`):
its rate moves time and its calendar writes the date, from 2027-01-01. The desk has its own clock `dsrclock` under its
`state/` folder, so the desktop clocks are untouched. `dsr_op clock <ms>` steps it and writes one DAY row per game day
(`ops/dsr_clock.h`). Ticker speed sets the rate (x21600 at speed 1, a day in 4 s). No clock daemon runs.
The market month is still 30 ledger days (interest, book growth), while the date shown is the real calendar.
Windows: `lc_clock` now builds with the harness's gcc front (`&.widgits/_shared-lib/harness/ops/+x/win-path`), via
`livedesk-clock/ops/build.ps1`. Other house time code not reused yet: piececraft's `pc_clock_daemon.c`, MSR `wsr_clock.c`.

## Options and futures built (2026-12-25)
Buy or Sell now opens Trade Commodities, Call and Put Options, Trade Futures. Calls and puts: 1, 3, 6 or 12 months at
today's price, 1% of the shares a press, max 10%; sell back, exercise (Other Trans), settle mid-month. Premiums use
the one watched quote list as percentages of price. Futures: the five commodities, one contract (ten desk lots) a
press, 5% margin, 1% fee, marked every price move, short of cash the bank lends. Ours, not the game's: the value of
an option away from the money, contract size, no choice of strike or futures month, no option writing, no stock index.
Harness 78/78; the options view seen on screen, no trade made on screen.

## Bonds, lawsuits and assets for sale

Built: Issue Bonds (a quarter of book at 9%, or half at 12%), Buy Back or Call Bonds, Buy and Sell Corporate Bonds (price in percent of par from coupon against the loan rate), Harassing Lawsuit, For Sale Items (a tenth of one company's book at 95%), and a 3% worse price once a futures position passes ten contracts.
Invented and not from the game: those sizes and rates, that bond money earns 10% a year, the ten-contract threshold (the game's figure for the stock index is 100), one offer a month. Bonds never mature or default. Lawsuits have no court outcome or countersuit.
Harness: 88/88. Buy or Sell view checked on screen; the other new views were not.

## Government and central bank

The owner's direction (2026-12-25): use what the reference sim appears to use, plus the msr / wsr-preferred standards in their code.
- Starting rates as the reference shows on a new game: prime 7.25, long government bond 7.25, short 6.50.
- Central bank: meets each quarter, Taylor rule from projects/lsr/!.lsr-nnex (2 + inflation + half of (inflation-2) + half of (growth-3)), prime 3.25 above it, moves at most 0.25 a meeting, between 3.25 and 15. Inflation is the five commodities' change, growth is total book value's change.
- Home government: WSR_PAL-PREFERED's gov_Inland figures (companies.pdl GOV row). Yearly it taxes cash (yours and the computer players') and then holds, raises its rate or cuts spending as gov_decide.c does. Debt moves with its deficit.
- Government bonds now price from those yields. General report shows the rates and government.
Differences from the port: one government taxes you (its tax_loop lets all seven each tax everyone, 42% a year); companies pay no tax because the desk gives them no cash; the step sizes (tax +1 point, spending -5%) and the 3.25 spread are invented. Banks and insurers are not built.
Harness 90/90; General report checked on screen.

## Taxes as in real life (replaces the yearly tax on cash above)

Owner's rule (2026-12-25): when in doubt, do what is done in real life; forex and the like come later, mirroring the reference comes first (our reading of "normal mirror fx").
- You pay US federal income tax once a year, 2026 single-filer figures (rows in companies.pdl). Gains held more than a year and dividends: 0/15/20%. Shorter gains, interest and chief executive pay: 10 to 37%. 16,100 standard deduction. Net losses offset up to 3,000 of other income, the rest carries forward. 3.8% surtax above 200,000. Futures are marked to market at 60% long term. Tax you cannot pay becomes a loan.
- Companies pay 21% on what they earn. The government's yearly decision can raise it.
- Simplified or missing: average cost and first-purchase date instead of tax lots; no wash sales; gold and silver taxed like shares (really up to 28%); loan interest not deducted; no state taxes; computer players pay no tax; no inflation indexing of brackets.
- Figures came from web search of secondary sources, not the IRS text. The 21% company rate and qualified dividend treatment are from general knowledge.
Harness 92/92. The changed General report was not rechecked on screen.

## Banks and insurers (first pass, from the game's text; its bank menus are not watched yet)

- Hollow Oak Savings is a bank, Bramble Mutual Assurance an insurer (kind= in their state.txt). Financing adds Start Up Bank and Start Up Insurer at ten times an ordinary startup, the game's 1,000 M against 100 M.
- A bank holds business, consumer, prime mortgage and subprime loans, funded by deposits and, past those, by other banks. Buy or Sell, Buy/Sell Loans moves each by a quarter of its equity, up to ten times equity in total.
- An insurer earns on long bonds and subprime securities and pays 3 to 11% of its reserves a year on underwriting.
- About one month in sixty a fifth of a subprime book is written off.
- Your own loan interest goes to your bank; Other Trans, Change Bank moves to another bank.
- All sizes, spreads, loss rates and the ten-times cap are invented. Missing: loans to named companies, loan freezing or calling, bank failure and deposit loss, reserve rules, different options rules.
Harness 98/98; Bank Loans and Financing views checked on screen.

## Named bank loans (2026-12-27)
A bank buys, sells, calls in half of and freezes loans to named companies. Rules and what is invented are in MARKET-SIM-DSR-DESK-LOGIC-MAP-2026-12-27.md. Harness 103/103. Seen on a test copy of the window; not played over many months.

## Small window is the default (2026-12-27)
The owner uses and tests the small size (1005x640), so check new menus there first. In the news box keep two buttons a row, about 25 characters a button; rows of three cut the words off. A width in dsr.css does not change a button inside a row.
