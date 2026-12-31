# Desk Street Raider: menu logic map (2026-12-27)

> **Owner rule (2026-12-30): custom mode is never deleted, though it is not parity.** See MARKET-SIM-CUSTOM-MODE-NEVER-DELETE-RULE-2026-12-30.md.

For players and new agents. It says which button opens what, when a button shows, and where the logic lives.

## How a press works
1. You type the button's nav number and Enter (or click it). Numbers change as menus open, so read them off the screen.
2. The button runs `ops/+x/dsr_op` with a verb (the `code` words below).
3. The verb writes one row to `state/ledger.txt`, or a REFUSED row with the reason.
4. `dsr_manager` replays the ledger (rules in `ops/dsr_core.h`) and publishes what `dsr.xhtpm` draws.
Nothing on screen is stored anywhere else. A list or menu button pressed again closes it.

## Two windows (2026-12-28)
The desk (`dsr.xhtpm`) keeps the headlines. Every menu, report, list and question opens in a second window (`popup.xhtpm`), as in the
reference game. Both read the same `state/ui.txt`: `news_*` is the report (popup), `head_*` is the headlines (desk).
`dsr_manager` starts one hidden popup with the desk, shows it while a report is up (beside the desk if the screen has room) and hides it
when the report is off. CLOSE, or the popup's x, writes `REPORT|off`. Closing the desk closes the popup. `popup.css` is a copy of
`dsr.css` made at each start: edit `dsr.css` only. On Linux a popup is started for each menu instead of kept hidden (not tested there).

## The top menus (one click opens, Esc or a second click closes)
| Menu | Items | Verbs |
|---|---|---|
| File | Restart, Open Saved Game, Save Game, Save Game As, Exit | `report-start`, `report-opengame`, `save`, `report-saveas`, `report-quit` |
| Companies (ours, not in the reference game) | how many companies the next new game has; `*` marks the choice | `size-N` |
| Game Options | High Score, New Game Setup, Economy, World Screen | `report-highscore`, `report-setup`, `report-gameopt`, `report-world` |
| Settings | the reference game's order, then Look (ours). No Cheat Mode on purpose | `report-speed`, `report-currency`, `set-0` to `set-9`, `sweep`, `look` |
| Help | Desk Street Raider HELP, About | `report-help`, `report-about` |
A dropdown is a trigger with an `id` and `onclick="ACTIVATE"`, plus `dropdown-child` items with `target_id`, placed straight inside the
same panel (not inside a row, and not straight under the page: there they are drawn at the bottom of the window).

**Selected company** is the one in "Active Entity Selected". **Control** means you hold 20% or more of it and no other player holds as much. Most company actions act on the selected company and need control.

## Always on screen
| Area | Buttons | Verbs |
|---|---|---|
| Top | File, Companies, Game Options, Settings, Help (dropdown menus, below), TICKER | `ticker` |
| Research | Select Player, My News, Select Corp., Select (back to the last company), Entity Info, General | `player` (you become the active entity: the box and Entity Info follow; picking a company switches back), `report-news`, `next`, `pick-TICK`, `report-entity`, `report-market` |
| Transactions | Buy Stock, Sell Stock, Buy / Sell, Management, Financing, Other Trans., Borrow, Repay Loan | `buy`, `report-sell`, `report-trade`, `report-manage`, `report-finance`, `report-other`, `borrow`, `repay` |
| Active Entity | Stock Symbol box, Go | `symbol` with the typed text (Enter), or without it (Go reads the box from `cli_io_state.txt`); writes `PICK|TICK`, or refuses with "No company found with stock symbol ..." |
| Other | END TURN, Misc Menu, Chart | `end-turn`, `report-misc`, `report-chart` |
| Quick search | Research, Portfolio, Futures, Profile, Options, Recall, Earnings, Shareholders, My Corporations | `report-*` |
| Watch list | Add or Delete, Select, Fill, Clear, window size | `watch`, `watched`, not built, `unwatch`, `view` |

## Settings
Ticker speed (`speed`) and Look (`look`): Classic, Night, Paper, Soft grey. Colours only, muted, so they are easy on the eyes. A look is kept with the game.
Each element in `dsr.xhtpm` carries `btn-`, `box-`, `title-`, `ink-`, `buy-`, `sell-`, `gold-` or `newsbox-${th}`; the colours are in `dsr.css`.
A new element needs its class or it stays Classic.

## Help
Help, Desk Street Raider HELP opens 12 topic buttons; a topic shows its page, with All topics and Next page. The words are in `help.pdl` in the desk folder (5 lines a page, 64 characters a line). Change them there; no rebuild is needed.

## The menus
```
Sell Stock
  one button per holding (pick-TICK), then Sell (sell)
Buy / Sell   (advice on top; order of the reference game)
  Buy Stock (report-buy), Sell Stock Short (short), Cover Short Position (cover)
  Trade Government Bonds and Trade Commodities (report-goods): buy/sell 7 goods, bonds included (abuy-K, asell-K)
  Call and Put Options (report-opt): buy 1, 3, 6, 12 months; sell
  Trade Futures (report-fut): crude, gold, silver, wheat, corn
  Buy / Sell Corporate Bonds (bond-buy, bond-sell)
Management
  Elect Me / Resign As CEO, Dividend, Productivity, Growth, Change Managers, Restructure
  Antitrust Suit (`antitrust`: opens `kat`, the claim and an offer; `katy` Yes or No. Being sued opens `kad`, then `kady`)
Financing
  always:      Start Up New Corp. / Bank / Insurer, Capital Contribution
  if control:  Public or Private Stock Offering (private asks Yes/No),
               Issue Bonds (2 sizes), Buy Back or Call Bonds, Extraordinary Dividend,
               Taxable Liquidation (asks Yes), Spin-Off; Tax-Free Liquidation (not built)
Other Trans.
  always:      Harassing Lawsuit, Exercise Call/Put, Buy or Sell Bank Loans, Change Bank,
               For Sale Items (then "Buy the offered assets");
               Spread Rumors (`rumor`, one a month); Interest Rate Swaps (not built)
               Amount button under Harassing Lawsuit sets the legal fees (1 to 5 times)
  if control:  Increase / Decrease Earnings
  if control of a BANK:  Call in Bank Loan (report-lcall), Freeze/Unfreeze Loans (report-lfreeze)
```

## Banks and insurers
```
Buy or Sell Bank Loans (report-loans)          needs control, and a bank or insurer selected
  bank:    Buy/Sell Business  -> a list of named loans (report-lbuy, report-lsell)
           Buy/Sell Consumer, Mortgage, Subprime -> one step each (loan-b-K, loan-s-K)
  insurer: Buy/Sell Subprime only
A named loan in a list shows: borrower, amount, rating, yearly rate, offer price.
  press it in Buy list    -> the bank owns it (nl-B-TICK), paying 108% of the amount
  press it in Sell list   -> gone from the books (nl-S-TICK)
  press it in Call list   -> half is repaid to the bank (nl-C-TICK)
  press it in Freeze list -> no new credit to that company, it grows half as fast (nl-F-TICK)
```
- The lists show at most 6 companies. A bank's loans total at most ten times its equity.
- Only ordinary companies borrow by name. Each has one lender.
- From the reference game: the four loan kinds, the list columns, calling takes half, freeze per borrower.
- Invented here: ratings other than A, their rates, loan sizes, the 108% price, the frozen company's slower growth.
- Not built: freezing all competitors at once, sorting the list by rating, borrowers defaulting by name.

## Where to change things
| Change | File |
|---|---|
| A button, its label or place | `dsr.xhtpm` |
| When a menu shows, report text, list buttons | `ops/dsr_manager.c` |
| What a verb accepts or refuses | `ops/dsr_op.c` |
| Money rules, taxes, government, banks | `ops/dsr_core.h` |
| Companies and starting numbers | `companies.pdl`, `companies/TICKER/state.txt` |
| Help pages | `help.pdl` |
| Tests | `&.widgits/_shared-lib/harness/cases/dsr_market.pdl` |

Add a button to this map in the same commit that adds it to the desk.

## Opening it again (Windows)
Choosing the desk from Toys again opens another window and leaves the open one alone, the way cli-hq opens a new terminal. The first window plays the saved game in `state/`. The others keep their own games in folders under `instances/` named time-pid as rpg-edit does; a closed one is reused first and `window_id.txt` holds the #id on screen. Linux `button.sh` still closes the old window. Night is the default look.

## Financial Profile
Three pages with a Next page button: `report-profile` (assets), `report-profile2` (liabilities and equity), `report-profile3` (price, range, shares, dividend, debt to equity). The order follows the reference game; it is not its full sheet: ordinary companies here have one line of business assets, and there are no yearly earnings per share or credit notes yet.

## Clickable figures (2026-12-29)
`report-hist<k>`, row `REPORT|hist<k>`: 0 stock index, 1 your net worth, 2 prime, 3 long yield, 4 short yield, 5 GDP growth, 6 crude, 7 gold, 8 silver, 9 wheat, 10 corn. The history is not saved: replaying the ledger rebuilds it (`dsr_econ`, `dsr_econnote` in `dsr_core.h`), one value at each month end and the present one last. Only the last five years are drawn. An unknown number opens no chart. The window has CLOSE, and TRADE (`report-goods`) on the two bond yields and the five commodities. `set-7` (Stock Chart Size) makes it bigger. Drawn by `draw_popchart` in `dsr_manager.c`.

## Industry Group list (2026-12-29)
Between Active Entity and My Balance Sheet, a dropdown (`menu-indg`). A pick is `indg-<name>`, row `INDG|<name>`, and an unknown name is refused. It changes the group on the desk, the General menu's title, Industry Summary and Industry Projection. It does not change the picked company. Picking a company puts the group back to that company's own; Select Player leaves it. Watched in the reference game. `ind_rep` in `dsr_manager.c` turns the group into a company for the reports.

## Line of Credit (2026-12-29)
Yours after Select Player (`dsr_room`), the picked company's otherwise (`dsr_coroom`, our rule, shown only).

## Watch list Fill and Chart
Fill (`fill`, row `WFILL|all`) adds every stock you own or control. Chart (`report-chart`) opens the chart window: one bar a month from its lowest to its highest price, five years at most, a cross mark at the close. The second window reads `state/pop_ui.txt` (the same words as `state/ui.txt`, with its own `canvas_raw`). Months stepped whole (no ticker) have only the open and the close, so their bars run between those two.

## Interest Rate Swaps (Other Trans)
`report-swaps`. For the company on screen, if you control it: `swap-<p|l|s>-<r|p>` (prime, long or short government rate; receive or pay fixed), `swapx` ends it. Rows `SWAP|`, `SWAPX|`. Our own simplifications: the notional is the company's net worth, the term is one year settled monthly, the other side always accepts at the current rate, and ending early settles the months left at today's rate. The reference game lets you choose amount and quarters and finds a counterparty who may counter.

## File
The first button on the top row. `report-file`: Restart (`report-start`: New Game `new` or Open Saved Game), Open Saved Game (`load-1..50`, `load-before`), Save Game (`save`, to the last number used, else the first empty), Save Game As (`saveas-1..50`), Exit (`report-quit`: Yes closes the window, `CLOSE`; No is `report-off`). Opening or starting over first copies the current game to `before.txt` (Undo Open or New).

At start the helper asks "Do you want to continue the last game you were playing?" (`report-welcome`) when something was done since the last new game and you are not bankrupt. Yes is `report-off`, No goes to Restart. A file `state/no_welcome` turns it off (test copies only). The reference game also shows a quote box and a title picture first; we show neither.

## Going broke (no button; it happens)

- After any price move, debt past the credit line sells holdings (shares, goods, bonds, options), each with a headline.
- Net worth below zero: the news box shows BREAKING FINANCIAL NEWS, the entity box "... OUT ...", transactions 0, quotes "YOU ARE BANKRUPT!".
- Still usable when out: looking at reports and companies, File (save, open, new game), Settings. Every other move answers "You are bankrupt".

## Time, turns and living costs (no button)

- A turn holds 5 transactions. Passing time takes one at mid quarter and one at quarter end, so an idle turn ends after two and a half quarters.
- Each quarter end takes living expenses (`LIVING` in `companies.pdl`, cents) and an estimated tax payment up to 90% of the tax to date.

## Database Search (General, or Recall Search for the results)
- General, then Database Search (`report-search`): eight tests, each press steps one value and then off (`filt-0` to `filt-7`, `filt-x` clears; ledger rows `FILT|`). Free, no transaction.
- Display Results, or Recall Search on the main screen (`report-results`): up to 8 passing companies; press one to select it.
- Rules in `dsr_match` (`ops/dsr_core.h`). Earnings are our own measure: change in book value over the last year plus the dividend.

## Misc Menu (free, no transaction)
Stock Split 2 or 4 for 1 (`split-2`, `split-4`), Reverse Split 1 for 10 (`rsplit-10`), Prepay Income Tax (`prepay`), Borrow Money, Repay Loan. Splits need control. A press prepays 1,000.00 at most, and no more than 20% of net worth or cash plus unused credit. Not built here: name change, advance to a company and recall, other split sizes, automatic splits.

## General Research Menu
The General button opens the reference game's menu names: Economic Statistics, Interest Rates, View News, Largest Market Cap, Database Search. Not built: Market Share, Industrial Growth Rates, Industry Projection, Industry Summary, Who's Ahead, Most Cash, Largest Tax Losses, Who Owns What. The desk has no "cheap" label anywhere.

Added 2026-12-27: Who's Ahead? (you and the computer players by net worth) and Industry Summary (the selected company's industry: price to worth, credit, P/E, return, yield). The desk now has 24 companies in 10 industries (`industry=` in each company state.txt). Most Cash and Largest Tax Losses are left out because companies keep no cash or tax losses here. Harness uses its own ten-company list in `harness/fixtures`.

## Short selling (Buy / Sell)
Sell Stock Short (`short`) and Cover Short Position (`cover`), one lot a press, player only. Price changes move cash. You may short 20% of a company, all shorts half the public shares; net worth must be half the short value to open and a third to keep it, else forced buybacks. Liquidation forces a cover. Not built: paying dividends on borrowed shares, price push from short trades.

## LBO (Buy / Sell)
`lbo`: a company you control buys one lot of its own stock from the public at 25% over market; banks and insurers need an A rating; at most half its net worth a press (our limit). Merger and Greenmail are not built: both need companies to own stock in other companies, which the desk does not have yet.

## Company cash and company-owned shares
This replaces the earlier note that Merger, Greenmail, Most Cash and Largest Tax Losses were not built. Select a company you control, then another, then Buy / Sell: `cbuy`, `csell`, `merge` (30% premium, public votes 60% for: our figures), `green` (25% over market). Banks and insurers cannot stock-merge. Company cash and past tax losses are in each state.txt (`cash=`, `taxloss=`; first drafted by a free worker, script-checked). Past losses shelter earnings. General menu: `report-cash`, `report-losses`.

## Tax-free liquidation, Who Owns What, fifty save numbers
Financing, Tax-Free Liquidation (`fin-taxfree`): only a company wholly owned by one of yours in the same industry. General, Who Owns What? (`report-whoowns`): company stock holdings, swaps, your shorts. File, Save As and Open: numbers 1 to 50, eight a page, More numbers for the next page. Still a dead button: Antitrust Suit (there is no market share to sue over).

## Company sales, market share, antitrust
Replaces the earlier "Antitrust Suit still dead" note. Each company has `sales=` (first drafted by a free worker, script-checked). General: Market Share (`report-mshare`), Industry Projection (`report-iproj`). Management, Antitrust Suit (`antitrust`): sues the company with over half the industry. Our own figures: fee one step, odds 2 x share - 60 (at most 95), win takes 10% of its net worth and 8% off its price, one a year. Not built: Industrial Growth Rates, law firm choice.

## Advances, Credit Info, Diagram of Holdings, Industrial Growth Rates
Misc Menu: Advance to Corp. (`advance`, one step, to a company you control, earns prime) and Recall Advance (`recall-adv`). Entity Info: Credit Info and Diagram of Holdings. General: Industrial Growth Rates (every company grows 4% a year until its growth target is changed). Still not built: Name Change, Offer to Sell Stock, AutoPilot, fund fee, law firm choice, forgiving an advance. 2026-12-27: WSR itself was showing Not Responding, so nothing here was checked against the running game.

## Entity Info (checked against the running game 2026-12-27)
Company and player now have the two separate Entity Research Menus, same button names. New reports: Tax Basis Info, List Advances to Corps., Physical Commodities, and a company portfolio. The indicator box shows index, prime, long and short bond, crude, silver, gold, wheat, GDP growth and corn.

## Sweep cash, Sell Corporate Assets (2026-12-27)
Settings: Sweep Cash to Repay Loan? (`sweep`, ledger `SWEEP|`, off in a new desk, kept across new games). Buy / Sell: Sell Corporate Assets (`sell-assets`): a company you control, not a bank or insurer, sells a tenth of its non-cash assets at a 10% loss, booked as a tax loss, sales down a tenth, one asset deal a month. Sizes are our own figures; the game also offers choosing the amount and scrapping.

Buy / Sell also holds Buy Corporate Assets (opens the for-sale list) and Sell Corporate Assets. Clicked through by nav numbers on a test copy 2026-12-27: Advance, Recall, Diagram of Holdings, Credit Info, Sweep setting, Sell Corporate Assets (book value fell), both Entity Research Menus, Industrial Growth Rates.

## Testing (2026-12-27)
`&.hq-apps/dsr/tests/COVERAGE.pdl` records every action in 24 game states (4,728 cases, 0 bad) and which reference buttons are still MISSING. Spin-Off Subsidiary is now real (stock it holds goes to its shareholders, cost basis moves with value). Reports that came up blank (tax basis, who owns what, portfolio, advances, physical commodities) are fixed.

## Research screens matched to the running game (2026-12-27, late)
Seen on game 50 and copied (pictures 67 to 77 in the local archive):
- Entity Info keeps its button list; the reference's notes panel is our extra button, `report-enotes` (company) or `report-pnotes` (you), because the menu fills the box at the small size.
- Credit Info: rating, the loan rate and lending bank, bonds and cash, a warning about debt, your unused line.
- Diagram of Holdings adds the public's share. Industry Summary is ranked by return on equity.
- Tax Basis Info shows percent held, value, basis and totals (yours; company holdings carry no basis here).
- My News is split into news about you and news on stock you hold or control.
- Recall Search (`report-recalls`) with no test set opens the search screen and says no parameters are entered.
Added later that day, owner agreed to simple ratings of our own: Management (at least Good, Average or Poor; return on equity against the industry, or the market when alone, a tenth either side), Analyst (exact rating; price to book plus a step for management), value at most, hide not traded. Ratings also show on Research Report, Company Notes and Industry Summary.
Still not matched: industry supply and demand (the desk has no model of it). "Next qtr up" (2026-12-27) is matched with OUR projection: three months of what present settings and holdings earn, no luck in it; banks and insurers are not projected. The Earnings Report shows the figure. Its Chart did not open that day.

## Exchange-traded funds (2026-12-27)
Two funds, `companies/CMKT` (all operating companies) and `companies/LARD` (follows Food), `kind=fund`, advised by the insurer BRAM. From the reference help: a broker or insurer is paid 0.2 to 1.0% of assets a year, quarterly; search never lists funds; Set Fund Advisor Fee shows for a controlled adviser and costs one transaction.
OURS: asset value moves with the followed companies by market value and the fund trades at it; dividend is their average yield; nobody can control a fund; one fee for all of an adviser's funds (the reference asks per fund); steps of 0.2 (`afee`, row `AFEE|tick|n`, start 0.6%).
Not built: two-yearly review, new shares, firing the adviser, the 15% tax rule.
Screens: Research Report, Financial Profile (one page), General then Industry Projection shows Fund Investment Strategy.
A new game now has 26 companies; a saved game keeps the number it started with.

## Chief executive year-end bonus (2026-12-27)
From the reference help: up to 5 times the yearly base salary when earnings are positive and up over 15% for several years running (only years as chief executive count), double at 51%, and 1 times the base at 51% even with no growth.
OURS: base is twelve monthly salaries (0.1% of the company's book a month), "several" is two or more, the multiple is the number of such years. Paid at month 12, taxed that year, taken from the company (`dsr_bonus`). Not built: executive stock options.

## Companies selling options (2026-12-27)
Buy / Sell: pick a company you control, then the target. "X Sells Options" opens calls and puts for 1, 3, 6, 12 months; "X Buys Options Back" closes the oldest one. List Options on the seller shows what it sold.
From the reference help: any corporation may sell; banks and insurers only calls on stock they own; others need BBB and uncovered options under 25% of net worth, forced buyback past 50%; only covered calls on a company you control (now for you as a player too); calls by you and your companies at most 100% of the shares; none under 5.00 or over 1000.00.
OURS: strike is today's price, contract is 1% of shares (10% at most), settled in cash, no stock called away, no tax on the company.
Fixed on the way: control through companies you control did nothing when you held no shares yourself (`dsr_direct` compared other holders with your direct stake).

## Merger review (2026-12-27)
Buy / Sell: pick a company you control, then the target, then Merger. The review shows fees, the yes vote at 10, 25, 50 and 100 percent premium, and what antitrust will do; then pick an offer.
From the reference help: premium 5 to 100%; your stock votes for, rivals' against, the public by premium, other companies against under 20%; poor credit or a target near bankruptcy sinks it; antitrust can stop it; fees paid even on failure (40% lost vote, 60% antitrust); only a fair premium when you control the target; a failed try still uses a transaction.
OURS: fees 1% of the target's market value, public yes 45% plus half the premium, "poor credit" price under 40% of net worth, "near bankruptcy" net worth under 1.00 a share, fair range 20 to 35%, industry sales limit 65/50/40% by the law setting.
Since rule 8 (new games from 2026-12-30) these are the classic's own: fees (`dsr_mergefee`), votes against (`dsr_mergeno`), what the buyer's stock does afterwards (`dsr_mergeafter`), and the antitrust line (`dsr_trustlimit`, 55%, every company you control counts). The review and the question no longer tell the count of votes. Row 31 of the differences list has the figures.

## Executive stock options (2026-12-27)
As chief executive, on the first month of a quarter you may be granted 2-year calls. List Options shows them. "Sell Call" and "Exercise Call" on that company act on them after a year (bought calls are used first).
From the reference help: publicly traded only; quarter profit positive and above the year-before quarter; 1% of stock, 2% if up over 15%, 3% if you also hold over 50%; strike the higher of 5.00 or the price; none until the calendar year after election; unvested ones revoked if you are neither chief executive nor in control; the company pays their value (an expense).
OURS: exercise issues new shares; your net worth counts them only by the amount in the money. Pay is taxed as ordinary income (US practice).

## Fund review and tax (2026-12-27)
From the reference help: every other year very poor results can get the adviser fired and replaced; good results against the market can bring new shares; a fund with over 15% in one hand loses its tax exemption.
OURS: judged on two years' change in asset value against all operating companies (15 points behind fires, 5 ahead adds a tenth more shares); the new adviser is another insurer by chance (none other, no change); once taxed it stays taxed, on gains only.

## Supply and demand economy (2026-12-27)
Game Options: `Economy` Classic or Custom (dsr_op econ-mode), `World Screen` (report-world). Custom only: `Universe` (econ-universe, cycles the UNI lines of universe.pdl), `People` (econ-people), `Reserves` (econ-resources). Row ECON|mode|universe|people%|reserves% (0 = the universe's own figure).
New with the economy on writes WORLD, WFLAT and WGOOD rows after NEW. Each month: world_balance.c steps the five goods, then prices head for the stock-based fair price. Classic games have no WORLD row and behave as before.
Fixed: the Restart screen's New Game and Open Saved Game buttons never showed (their flag was also used by Settings and search); it is now show_nw.
Company link (2026-12-27): dsr_indx in dsr_core.h maps Mining to gold and silver, Food to wheat and corn, Shipping and Utilities to crude. Custom adds up to 0.5% of book a month to earnings. Entity or General menu, `Industry Projection`, shows it. Database search test `Supply/demand up` (filt-13).

## Choosing how much (2026-12-28)
Buy Stock opens `report-buy`: `buy-1/5/10/25/50` (percent of the company) and `buy-0` (most cash pays for). Over 5% the row carries an offer price 5% to 15% above market (steps ours). Sell Stock: `sell-25/50/100` of your holding. Borrow and Repay Loan: `borrow-25/50/100` of the line, `repay-25/50/100`. One order is one transaction. `buy`, `sell`, `borrow`, `repay` (fixed step) remain for tests.

## New game setup (2026-12-28)
Game Options, New Game Setup (`report-setup`): `setup-players` (default, 0, 1, 2), `setup-cash` (default, 1,000, 100,000, 1,000,000), `setup-years` (no end, 1, 5, 10, 20, 35), `setup-level` (1 to 4), then New Game. Rows SETUP| (kept) and GAME| (that game). Each level above 1 adds 1% to loan rates and 2% to a public offer premium (ours). When the years run out every move is refused until a new game.

## Several people at one desk (2026-12-29)
Rules, ledger rows and tests: MARKET-SIM-DSR-SEVERAL-PLAYERS-2026-12-29.
| Where | Button or box | Verb | Then |
|---|---|---|---|
| New Game Setup | People, or type 1 to 5 | `setup-people`, `tsuhum` | People and computer players are at most 5 |
| New Game Setup | Player names | `report-names`: `tname1` to `tname5` | 5 to 20 characters, no two the same |
| Before each turn | the notice "PLAYER 2 OF 3", OK | `report-off` | Moves are refused until it is pressed |
| Right menu | End Turn | `end-turn` | The next player who is not broke |
| Symbol box | a player's number, Go | `symbol` | After the end: that player's books. Before: refused |
| Other Trans, bank active | Call in Bank Loan, a player's line | `report-lcall`, `pl-C-n`, `kpcall` (1 to 50), `kpcallall` | Cash, then holdings, the largest first |
| Other Trans, bank active | Freeze/Unfreeze Loans, a player's line | `report-lfreeze`, `pl-F-n` | No new credit there; Freeze All Rivals includes players |
| Misc Menu, you active | Recall Advance on a company you took over | `report-hmq3`, `kpadv` | Repays the rival who lent it |

## Amount button and big sales (2026-12-28)
`amount` (row AMT|) steps 1 lot, 10 lots, a quarter, half, all; commodity orders, contributions and startups follow it. `sell-25/50/100` of a big block sells under the market and takes the price there; a public offer drags the price half way up (sizes ours).
The Amount button also sizes option buys and sales (up to the tenth-of-shares limit), futures (1, 10, or what a share of cash covers, at most 100) and company bonds (2026-12-28).

## Order sizes, game end, High Score (2026-12-28)
Amount also sizes company purchases and sales (`cbuy`, `csell`), short and cover, advances and recalls. When the years run out the box shows GAME OVER: FINAL STANDINGS. Game Options, High Score (`report-highscore`) lists left games from state/highscores.txt.

## Gap build (2026-12-28)

| Where | What | Verbs |
|---|---|---|
| Buy Stock, Sell Stock | if the order moves the price, a confirm screen first | `ask-buy-N`, `ask-sell-N`, then `buy-N`, `sell-N` |
| Menus with an Amount button | "Type an amount ..." box | `typed <desk> <house> <number>` |
| Select Corp. | industry list, then that industry's companies | `report-list`, `report-list0..` |
| Industry Projection | 6-month table; a big industry gets one heading line so all 7 show | `report-iproj` |
| Buy / Sell > Hedge TICKER | company hedges, controlled company only | `report-hedge`, `hbuy-<good>`, `hsell-<good>`, `hclose` |
| Misc Menu > Takeover Bid: Vote | vote on a bid for your company | `report-bid`, `vote-yes`, `vote-no` |
| My News | WORLD HEADLINES section | `report-news` |

Data: `events.pdl` (world news), `companies.pdl` rows `EVENTS`, `BIDS`, `BASE` (saved games with no count replay with 26).

## Sheets and small windows (2026-12-29)
- `ops/dsr_sheets.h`: reports as text sheets (`show_sh`, `tl_<i>_row`; symbol buttons in `tl_<i>_p`). The full text is in `state/sheet.txt`; PRINT (`print`) copies it to the saves folder. Page two is `report-<name>+2`.
- `ops/dsr_menus.h`: windows that are only buttons and at most one box (`bt_<i>_l`, `bt_<i>_a`, `bx_a`). A new one needs no markup. Verbs that open them: `report-goods`, `report-good0..4`, `report-fut`, `report-fut0..4`, `report-indexf`, `report-govb`, `report-bcall|scall|bput|sput`, `report-newco` then `newind-<name>`, `newcap`, `newname`, `report-setdiv|setprod|setgrow`, `report-speed`, `report-currency`, `report-whoowns` then `report-whofut|whophys|whoswap|whoopt|whostock`, `report-margin`, `report-broke`.
- Trades added: `ibuy`, `isell` (stock index futures, five times the index, ours), `mcall-goods`, `mcall-stock`, `mset-div|prod|growth` (typed).
- Margin call: a game whose ledger begins `NEW|n|2` stops the turn and asks. Suppress Popups sells without asking. A ledger with `NEW|n` replays by the old rule, so old saves are unchanged.
- Colours of the menu windows (Classic look only): `win_colour()` in `ops/dsr_manager.c`, rules `mc-` and `pn-` in `dsr.css`.
- The renderer keeps 256 style rules a sheet and drops the rest without a word. `popup.css` therefore leaves out the part of `dsr.css` between PLACING BEGIN and PLACING END; a rule both windows need must stand before it.
- Diagram of Holdings (`report-diagram`) is a picture: `draw_diagram()` in `ops/dsr_manager.c` paints it into the chart window. The same in words is in `state/sheet.txt`, for whoever cannot see it. `ptext()` now has the whole alphabet in capitals.

## 200 companies in 20 industries (2026-12-29)

- `companies.pdl` lists 200. The first 66 are unchanged and in the same order, so saved games replay the same: 130 of 130 older test games did, compared company by company with the program before the change (first written as 202; the other 72 files turned out to be other apps' ledgers). A new game starts with all 200; Game Options, Companies, still offers 66, 26, 5, 2 and 1.
- New industries, ten companies each: Airlines, Automobiles, Beverages, Chemicals, Drugs, Electronics, Machinery, Oil and Gas, Publishing, Retail. All names and figures are ours.
- A startup takes the place of the first company NOT in the game. A game of up to 66 therefore keeps the old name rule (`DSR_SET2`), or its first startup would have become the 67th company.
- What an industry sells or buys is in one place, `dsr_indgood` in dsr_core.h: Mining sells gold and silver, Food buys wheat and corn, Shipping, Utilities and Airlines burn oil, Oil and Gas sells it.
- Taxes on capital: carbon also falls on airlines, oil, cars and chemicals. Oil windfall and health care (drug companies, 5%, as watched in the reference) are new, level 4 only; Economic Stats shows them.
- Starting a company now asks for its country after the name (`newland`, `newlands`, row `LAND|TICKER|Country`), once, in the month it starts. The OK on the bankruptcy story and on the final standings opens the assessment (`iq`).
- Select Corp. shows up to 21 industries and 12 companies a page. The Industry Group drop-down scrolls when it is longer than the window.
- Speed with 200 companies: about 0.3 s to pass a month in the 20th year of a game (measured on windell).

## The windows of 2026-12-29 (rule 3) and the code behind them
Small windows are lists of buttons and at most one typed box (`mn_b`, `mn_t`, `mn_type` in `dsr_menus.h`). The manager publishes them, `popup.xhtpm` draws them, so a new one needs no new markup. A window's name is its `REPORT|` row; one starting with `k` is a question and closes when a new game starts.

| File | Holds |
|---|---|
| `dsr_trade.h`, `dsr_tmenus.h` | shorts, covers, options, futures by month, swaps, government bonds: rules and windows |
| `dsr_corp.h`, `dsr_corpwin.h`, `dsr_corpop.h`, `dsr_corpmenus.h` | company deals: rules, helpers, button verbs, windows |
| `dsr_cotr.h`, `dsr_cotrop.h`, `dsr_cotrmenus.h` | a company's own options, futures and goods: rules and ledger rows (`COPT`, `COPTS`, `CHT`, `CGOOD`), verbs (`kz...`), windows. Opened by the usual Buy / Sell rows when a company you control is the active entity |
| `dsr_suit.h`, `dsr_suitop.h`, `dsr_suitmenus.h` | antitrust suits: rules and rows (`TRUST|1` in a new game lets others sue, `AT2` files, `ATA` answers; the old `ATRUST` still replays), verbs (`kat...`, `kad...`), windows |
| `dsr_cobond.h` | company bonds held by a company you control: row `CCB`, windows `kzv`, `kzvb`, `kzvd`, `kzvy` |
| `dsr_earn.h` | rule 6 (`NEW\|n\|6`): what each company earns (its own lasting part, its industry, luck), its dividend when nobody controls it (reviewed once a year), what it is worth. From rule 7 (`NEW\|n\|7`) also banks and insurers, and their deposits and reserves. No rows of its own. Measuring tools and how it was fitted: the comment at its top |
| `dsr_bonds.h` | company bonds that fall due, rule 5 (`NEW\|n\|5`): who starts with bonds, price from the yield, call price, the day they are due (cash, then the bank, then assets, else past due). No rows of its own: all of it follows from the seed and the month |
| `dsr_howmany.h` | "how many?" and "sure?" windows, reports `hmq<k>` and `hmc<k>q<n>`: 0 buy bonds, 1 sell bonds, 2 advance, 3 recall, 4 offer stock, 5 sell assets now, 6 offer assets, 7 advisor fee |
| `dsr_more.h`, `dsr_opmore.h` | save questions, closed holes, last-year rules |
| `dsr_look.h` | Select Corp. by letter, My News, all headlines, company loans, splits |

| Menu | Button | Window | Then |
|---|---|---|---|
| Buy / Sell, you | Buy Stock, Sell Stock Short, Cover, bonds, options, futures, goods | `buy`, `short`, `cover`, `govb`, `bcall` and others, `fut`, `goods` | amount, then `ask-yes` |
| Buy / Sell, a company you control | Buy Stock, Sell Stock | `cobuy`, `cosell` | symbol, amount, Yes (`CTRD`) |
| same | Merger | `kmnew` (asks the target), `merge` (review), `kmergeyq<premium>` | `kmergey`; `kmdiv` if the government wants assets sold, `kmdivy` or `kmdivn` (`DIVM`) |
| same | Greenmail | `kgrnq` | holder, percent, Yes |
| same | LBO, Buy and Sell Corporate Assets | `klbon`, `kass`, `kassn`, `kassy` | seller, cost, Yes |
| Financing | Issue Bonds, Buy Back or Call Bonds, Extraordinary Dividend, offerings, Spin-Off, liquidations | `kbonn`, `kbony`, `kxdiv` and others | amount, Yes |
| Other Trans. | Lawsuit, Spread Rumors, Change Bank, loans, swaps | `ksuit`, `krum`, `kloann`, `swform` | target, amount, Yes |

Every window that asks for an amount has a box to type in as its first line (skill `dsr-number-input`). Parts of an option: `kze` (sell how many), `kzh` (buy back how many), `or<e or s><n>` (executive options); the rows `COPTS`, `CBKS` and `ESOX` carry the number at the end, without one they mean all. `CASSET` and `OASSET` carry the sum in cents, without one a tenth.

The page flags for the two Buy / Sell lists are `show_t1` (a company you control) and `show_t2` (you, or a company you do not control). Two flags with one name break a page without any error: check that a new name is not in use.
Help: `help.pdl`, at most 6 lines a page and 20 topics; one more topic needs one more button in `popup.xhtpm`.

Added 2026-12-30: `corpen<cents>` is the warning before a company pays its loan back early (levels 3 and 4); Yes is `corx-<cents>`, No goes back to `corepay`. `results` is a report sheet (`sh_results`): companies, or with "Has Bonds" checked every bond issue sorted by credit rating; a symbol selects the company. The report `write` still exists but no button opens it (Buy / Sell, Options replaced it).

Added 2026-12-30, rule 9 (new games): a rating is one of AAA, AA, A, BBB, BB, B, CCC, CC, C, D and goes by debt against net worth (`cr_grade` in `dsr_grade.h`), so what changes it is borrowing, repaying, bonds, new stock, buy-backs, extra dividends and profits, not the stock price. Repay Loan (`report-corepay`, `cor-25/50/100`, `tcor`, ledger `COREP|T|cents`) pays what the company drew first, then the loan it began with. In Database Search the credit test (`fchk-6`, `fchg-6`) steps from C to AAA and starts at BBB. Below BBB: no uncovered options or futures, and its bank may call the loan. CC or worse: no extra dividend, no first dividend, no buy-back of bonds or stock, no change of bank. D: no stock or bond offering. Older games keep the four grades by price.

Added 2026-12-30, rule 10 (new games): the confirm windows of Buy, Sell, Sell Stock Short, Cover and the same for a company have no commission line, because the cost is in the price (`dsr_orders.h`: `or_open`, `or_tender`, `or_sell`, `or_short`, `or_cover`). What you see is what you pay or get. After a buy the market stands half way to your price; after a sale it is lower, and mostly comes back at once; after a forced sale it stays down, with one headline for each company sold.

Added 2026-12-30, rule 11 (new games): Other Trans, Spread Rumors and Harassing Lawsuit keep their windows (`krum`, `krumy`, `ksuit`, `ksuitn`, `ksuity`); what follows a rumor comes with the month's end as headlines (`dirt_month` in `dsr_dirt.h`). A second rumor is refused until then, and a second suit against the same company until the first is over.

Added 2026-12-30, rule 12 (new games): rumors and suits the computer players start come with the month's end as headlines, with no window of their own (`dirt_rivals` in `dsr_dirt.h`).

Added 2026-12-30, rule 13 (new games): each computer player's turn may found or run its own holding company (`dsr_botco` in `dsr_botco.h`, called from `dsr_bots`). Its company is not for sale: nobody else holds a share.

## Custom mode (2026-12-30, owner rule: never deleted)
- **Where:** the New Game window, button "Mode: classic/custom" beside Start New Game. Classic is the default. Not the same thing as Game Options "Economy: Classic/Custom".
- **What changes in custom:** computer players choose their trades with `brain_op` from the weights in `players/computer.pdl` (our own numbers), copied into the ledger at New Game. The date line shows " - Custom mode".
- **hai:** `hai/play-win.ps1 -Desk <folder>` answers "why did bot-2 buy?" from `state/botwhy.txt` and takes "lesson: ... more/less" after a y, through `dsr_op teach`. `dsr_op weights <desk>` shows the current weights.
- **Not yet seen on screen:** the Mode button and date suffix have not been photographed or clicked.
