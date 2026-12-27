# What the real game says about its own rules (2026-12-25)

Source: readable text inside the owner's copy of WSR.EXE (read only, not
changed), and the earlier port's notes in `44.xyz.01.00/014.wsr-pal*/`.
Everything here is in our own words. Text in a program says what a
screen tells the player; it does not show the formula behind it, and the
order of lines in the file does not prove which prompt they belong to.

## What the earlier port (wsr-pal) knew and did not know
- Its handoff found the old open C source mostly menu shells: price
  math, news and founding a company work; trading, financing and
  management have no logic there.
- So its R&D, marketing, growth and dividend effects are invented, and
  its own comments say so. Do not copy those numbers as "the WSR rule".
- Its architecture note cites a 7058-line official manual. That file was
  not found on this machine or on the publisher's public pages.
- Useful from it: stock price is a formula, not an order book; mergers
  need a premium and a vote; startups have a minimum capital; the owner
  wants real WSR behaviour and our extensions as selectable modes.

## Management (from the game's text)
- You can be chief executive of a company you control; one office at a
  time, with a salary, a bonus and sometimes stock options.
- A controlled company's policies are yours to set even when you are not
  its chief executive: growth rate of capital spending, productivity
  spending (R&D or marketing, depending on the industry, as a share of
  sales) and dividend.
- The dividend is an amount per share per year, not a share of earnings.
  A poor credit rating can block starting one.
- AutoPilot: a global switch and a per-company button. When on, the
  program runs your companies except the one you head.
- Also on the menu, by industry: fire the managers, restructure (write
  off assets, board may refuse), antitrust suit, ETF fee.

## Financing (from the game's text)
- Startup: at most one a year. You or a company you control pays in.
  Start-up costs are up to 10% of the money put in, with caps (25M
  holding, 100M industrial, 200M bank or insurer) written off in the
  first quarter. Banks cannot invest in startups. A holder is limited to
  15 stocks. You pick industry, name, symbol and country.
- A new company has no public market until it does a stock offering.
- Public and private offerings go through underwriters or investors, who
  can refuse, and refuse a second one too soon.
- Capital contribution instead of new shares when already 100% owned.
- Bonds can be issued, bought back below par, or called.

## Trading
- Buying control of a company forces you to cover a short in it first.
- The sale screen warns about capital gains tax before you confirm.

## Changed in the desk today
| Rule | Was (made up) | Now |
|---|---|---|
| Dividend | 0/25/50/75% of earnings | $0, $0.50, $1, $2 a share each year, a twelfth paid monthly |
| Setting policies | needed to be chief executive | control is enough |
| Chief executive | any number at once | one company at a time |

Harness `dsr_market`: 43 of 43 pass. Not seen on screen after this change.

## Still ours, not verified against the game
The dividend button's four steps and monthly timing; what productivity
and growth do; the chief executive's pay; control meaning more than half
the shares; growth steps 0/5/10/20. To settle these: play the real game
and watch one controlled company across several quarters.

## Watched on screen (2026-12-25, new unsaved game). This overrides anything above.
| Fact | Seen |
|---|---|
| Control | A 25% holder controlled Unilever with 75% public. The exact threshold is still unknown. |
| Dividend box | Dollars per share per year, with a range. On a $9.97 new company: 0 to 1.99. |
| Productivity box | Percent of sales, 0% to 30%. Beverage company: marketing and advertising, default 2%. |
| Growth box | Growth of capital assets, -10% to 60%. |
| Startup | Player pays in, minimum $100M (bank or insurer $1,000M). $500M paid, cost $50M (10%). Then industry, amount, name/symbol, country. Owned 100%, not publicly traded. |
| Transactions | A counter of transactions remaining; the startup used one. |
| Profile | Shows credit rating, credit line, borrowing rate over prime, dividend, % of sales on marketing, growth rate, controller, public percent, tax loss carryover, credits, CEO salary, earnings dates, bonds and call price. |
| CEO salary | Unilever showed about $9.47M a year plus possible bonus and options. |
| Company menu | Elect CEO of TICKER, Resign, Change Managers, Dividend, Productivity, Growth, Restructure, Antitrust Suit, AutoPilot. |
| Financing menu | Startup, Capital Contribution, Public and Private Offering, Issue Bonds, Buy Back or Call, Extraordinary Dividend, Tax-Free and Taxable Liquidation, Spin-Off. |
| Other Transactions | Harassing Lawsuit, Spread Rumors, Exercise Call, Exercise Put, Change Bank, Interest Rate Swaps, For Sale Items. |

Desk change: control is now a quarter of the shares (was more than half). Harness 43/43, not checked on screen.
Still to do in the desk: per-industry productivity percent, the growth range, the Financing and Other Transactions menus.
Still missing: Misc Menu (the button did not open it here).

## Financing and Other Transactions in the desk (same day)
Both menus open with the watched button names. Working: Capital Contribution (one borrow-step of your cash into the
company's book) and Extraordinary Dividend ($1 a share from book to every holder), both needing control. The fixed
amounts are ours; the real game asks for one. Unlike the real game, the player cannot contribute without control.
Every other button says it is not built yet. Harness 45/45; not checked on screen.

## Start Up New Corp. in the desk (same day)
Works: $2,000 paid in, a tenth lost to start-up costs, you own all of it, one a year. Takes the next unused company
if the game started with fewer than all, else "NEWn". Differences from the real game: no choice of industry, amount,
name or country, and the shares can be sold at once (the real one needs a stock offering first). Harness 47/47.
Seen on screen: both menus and the startup.

## Photographing the desk without taking the screen
`.claude/skills/windows-house-driving/shot.ps1 -Id <window pid> -Out x.png` photographs the window in the
background. Drive by nav number through `#.desktop/entity_menu_history/<pid>.txt`. Numbers shift when a menu opens.
Run a scratch copy of the house so the real ledger is untouched.

My News, Entity Info, Select Player and Game Options now show information. Productivity steps 0 to 30% and growth steps -10 to 60% follow the watched ranges; their economic effect is still ours.

## Watched: Financing and Other Transactions on a brand-new owned company (2026-12-25)
| Button | What the game did |
|---|---|
| Issue Bonds | Refused: too new, no earnings history. |
| Public Stock Offering | Refused: needs a few years of earnings before an IPO; wait a year or two. |
| Private Stock Offering | Asks: sell to you or a company you control? "No" finds an outside investor. |
| Buy Back or Call Bonds | Refused: no bond issue outstanding. |
| Extraordinary Dividend | Asks for a total amount, capped at the lesser of available funds and a stated limit (288M on a ~450M company). |
| Taxable Liquidation | Warns: cash to holders is taxable; company must first sell assets, close positions, pay all debts; losses and credits are lost. |
| Spin-Off | Refused: owns no subsidiary stock. |
| Harassing Lawsuit | Asks for the target's symbol (with Look Up). |
| Decrease Earnings | CEO builds a contingency reserve: at most 10% of the quarter's projected result at a time; lowers reported earnings; cancellable before the release. |
| Increase Earnings | Draws the reserve down; refused when there is none. |

A controlled company's Other Transactions has the two earnings buttons; an uncontrolled one does not.
Desk now: the reserve (fixed tenth-of-a-quarter steps, moves book value; the real one moves reported earnings), and the
bond and spin-off refusals. Harness 51/51; the menu seen on screen.
Still to build from this table: private offering, IPO and bond conditions, liquidation, lawsuit.

Desk now also: private offering (you or an outside investor), public offering (refused until a startup is 24 months old), one offering a year, Issue Bonds refuses a new company. Each company has its own share count. The 24 months and one-a-year figures are ours. Harness 53/53; the private offering seen on screen.
Still to build: liquidation, lawsuit, bonds for seasoned companies.

Desk now also: Taxable Liquidation asks Yes, pays book value to holders and closes the company. No tax or asset-sale steps yet. Harness 57/57, this screen not seen.

## Watched: turns and management (2026-12-25)
- **Turns:** each player has a count of transactions (5 seen for a bot's and our next turn). Using the last one ends
  the turn; "<player>'s turn begins now" and the computer players play. END TURN does the same early.
- **Change Managers:** happens at once, no question: "the executives have been dismissed". News names you.
- **Restructure:** asks what percent of business assets to write off, at most 50%.
- **Antitrust Suit:** asks for the symbol of a company in the same industry (with Look Up).
Desk now: Restructure (10% a press) and Change Managers (news only; its effect is unknown). The desk has no turn or
transaction count yet, which is the biggest remaining difference in how it plays.

## Time and turns (watched 2026-12-25; important to jb)
- **Time is days, and the stock ticker moves it.** "In W$R, time progresses as the stock ticker moves." Ticker off: the
  date did not move in 30 s. Ticker on: it moved day by day (June 17 to June 26 in about 20 s at speed 50).
- **Speed** is Settings > Ticker Speed, 1 (slowest) to 100. Exact seconds per day per speed is not measured.
- **A turn is separate from the date.** Over 20+ ticker days Transactions Remaining stayed 5 and the turn did not end.
  Ending a turn lets the other players move; the date then had moved only a day or two.
- In house: `MarS.StreetRace.wsr]Q]k32/wsr_clock.c` runs a clock process that advances the date from real time using
  the `ticker_speed` setting (values cent, sec, min, hour, day), and shows "Day Passage Speed".

## Options and futures (watched 2026-12-25)
- **Buy call:** asks a symbol (Look Up), then a strike from 75% to 125% of the price (default the price), then lists
  expiry months with the asked price per share and "cost of 1%". Then a percent of the company's shares, **max 10%**.
  1% commission, confirm box. Bid is a little under ask (0.63 against 0.64).
- **Life:** expires mid-month; may be bought back / sold before; exercise before or at expiry only if enough public
  shares; in the money at expiry it is exercised or settled for the difference, else worthless; a setting can refuse it.
- **One quote list** (price 30.74, strike 30.74): 1 month 0.64, 2: 1.10, 3: 1.50, 4: 2.00, 5: 2.41, 6: 2.62,
  7: 2.97, 8: 3.15, 9: 3.40, 10: 3.61, 11: 3.76, 12: 3.95, up to 18: 4.77.
- **Futures desk:** crude, gold, silver, wheat, corn, stock index; then Buy, Sell, Cover Short, Sell Short, to
  Physical, Positions. Months listed with rising prices (about 0.8% a month for oil). An oil contract is 10,000
  barrels. **Margin 5% of the contract's value plus 1% commission**; falls in value must be paid in, rises are
  released to you. The order box says how many contracts your funds allow.

## Bonds, lawsuits, assets for sale, futures limits (watched in the owner's saved game 50, not saved)

- **Issue Bonds.** Refused while an issue is outstanding (buy it back from holders first). Otherwise it first asks how much bank debt to pay off (2% prepayment penalty), then the face amount (Andina could issue up to 28,633 M), then the underwriters' terms: at that size 15% coupon, maturing 2096, rated CC. A smaller issue may get a better rate.
- **Buy Corporate Bonds.** Quoted in percent of par with rating, coupon, maturity and the amount publicly traded (SCE: A, 11.50%, 2089, 108.26%, 563 M).
- **For Sale Items.** Business assets offered privately at 95% of cost, no commission, each offer with an expiry month, listed by industry.
- **Harassing Lawsuit.** Pick the target, spend 100 to 500 M on legal fees; the defendant is forced to spend a similar amount.
- **Futures limits.** One stock index contract is 10,000 units (519.95 M), 5% margin deposit, 1% commission. Funds covered 805 contracts, but the floor only assures 100. A larger order gets a counteroffer from one seller: 402 contracts at 53,555 against a quote of 51,995 (about 3% worse), with an immediate unrealized loss.
- Not looked at this time: option limits, and futures limits for goods other than the stock index.

## Banks, insurers, loans and governments (read from game text and in-house code; bank and insurer menus not watched yet)

**Game text.** A bank or insurer needs 1,000 M of capital to start (others 100 M), start-up costs up to 200 M, and regulatory approval. Banks may not invest in startups. Bank balance sheet: business, consumer, prime mortgage and subprime loans, bad debt reserves; funded by demand deposits, CDs, interbank debt (Fed funds) and bonds. So banks do borrow from other banks, at LIBOR, more if poorly rated. Banks can buy and sell business loans with other banks and sell prime mortgage loans. A bank's business borrowers are real named companies; a lender can freeze or call a loan. Regulators can freeze lending, block mergers and dividends, and take over a broke bank. Insurers carry policy reserves, have underwriting profit or loss, and invest in bonds and subprime securities. Each company has one bank and can change it; a weak bank can lose your deposits. Rates listed: prime, government long and short bond yield, bank CD, LIBOR, consumer, prime mortgage, subprime.
**Unknown:** who moves the rates and how (only news text mentions the Fed), reserve ratios, and how options or futures differ for banks and insurers.

**In house.** WSR_PAL-PREFERED has governments (invented states) that raise, cut or hold taxes, a yearly tax_loop wired to its calendar, and a bank loan op for corps tagged industry=bank; loan rate 0.08 and bond rate 0.06 are fixed. Government bonds, a rate benchmark and real GDP are unbuilt roadmap items 2.2 to 2.5. LSR has a list of real countries with GDP and a setup op, plus Taylor rule notes for a Fed (not code). The chain-as-Fed design (2026-10-28) is design only. None of this was run today. The DSR desk has no banks, insurers or government; its rate is a constant in companies.pdl.

## Bank and insurer menus, watched in the owner's saved game 50 (not saved), 2026-12-27

**Bank (Borrow Bank, controlled).**
- Buy/Sell: stock, merger, greenmail, LBO, corporate bonds, government bonds, calls and puts. No Trade Futures, no commodities.
- Financing and Management: the same buttons as an ordinary company. Management advice says to buy bonds or loans with spare cash.
- Other Trans: Harassing Lawsuit, Spread Rumors, Exercise Call, Exercise Put, **Call in Bank Loan**, **Buy or Sell Bank Loans**, **Freeze/Unfreeze Loans**, Decrease Earnings, Interest Rate Swaps, For Sale Items. No Change Bank, no Increase Earnings.
- Buy or Sell Bank Loans: a list of eight (buy or sell business, consumer, prime mortgage, subprime), then GO. Buying a business loan offers a list of loans other banks sell: borrower, credit rating, loan amount, offer price, seller bank; or the program finds one for an amount you name.
- Call in Bank Loan: the bank's named business borrowers with amount, rating, percent of portfolio and rate (A rated at 9.25 with prime 8.25). Calling takes 50% of that loan.
- Freeze/Unfreeze: per borrower, after an earlier question to freeze all lending to competing players and their companies.
- Balance sheet: cash, subsidiary stock, options, government bonds, corporate bonds, business, consumer and mortgage loans, less bad debt reserves; long-term bonds, demand deposits, CDs, interbank debt (Fed funds), tax payable. Ratios include bad debt reserve and reserves to deposits. A bank sets the percent of net interest spent on advertising. It has no line of credit.

**Insurer (balance sheet of AIG).** Cash, subsidiary stock, options, government and corporate bonds, subprime securities, index futures, commodity margin; bonds issued, bank loan, insurance policy reserves, tax payable, reserve for contingencies. So an insurer can hold futures. Its menus were not watched: the player does not control AIG or AFLAC, and Prudential (controlled) was selected when the screen was handed back.

## Watched and read 2026-12-27: chart, watch list, insurer menus, swaps
- **Chart:** its own window, "NAME (SYM) Stock Chart": monthly high-low bars over about five years, current price, CLOSE.
- **Watch list** (help text): limit 15. Add/Delete works on the company on screen. Fill adds the stocks you own or control
  ("All stocks you own or control were already on the list"); on a full list it asks "The list is full -- empty (clear)
  list?". Clear asks before deleting all.
- **Insurer Management menu:** Elect CEO, Resign, Change Managers, Set Dividend Payout, Set Productivity Spending, Set
  Growth Rate, **Set Fund Advisor Fee**, Toggle AutoPilot. No Restructure or Antitrust button was on it.
- **Insurer Other Transactions:** Harassing Lawsuit, Spread Rumors, Exercise Call, Exercise Put, Change Bank, Decrease
  Earnings, Increase Earnings, Interest Rate Swaps, For Sale Items, **Buy Subprime Mortgages, Sell Subprime Mortgages**.
- **Interest Rate Swaps window:** rate type (long government bond, short government bond, bank prime); **long = receive
  the fixed rate, short = pay the fixed rate**; the current fixed rate is shown; notional up to 500,000 million;
  beginning and final quarter/year. Buttons: OFFER (finds a counterparty, who may counter), SWAP INFO, VIEW LIST,
  TERMINATE A CONTRACT (may cost a fee; none if you control both sides), EXIT. No offer was made.
- **Misc Menu:** still would not open.

## Bankruptcy, watched in the real game 2026-12-27

Driven on a copy-protected game 6 (saves backed up first, nothing saved, no cheats, popups on): the player bought the largest crude oil futures position offered (64,514 contracts, borrowing to do it) and let the ticker run. Screenshots 57 to 66 in `XO/12.Dec/dec-24/wsr-menu-archive`.

In order:
1. Margin call with a negative cash balance. First question: liquidate futures before selling stocks? (Y/N)
2. Second question: pick the stocks to sell yourself? On No the game auctions or force-sells a percentage of a holding, one popup per sale.
3. At futures expiry with physical delivery on: "lacks funds to take physical delivery", then it dumps the commodity, or takes delivery, stores it, charges monthly storage and asks to liquidate the physical holding on each new margin call.
4. Margin calls also unwind option positions in the player's company. Credit line shows Zero.
5. Net worth below zero: "Bankruptcy Notice" popup, a full news screen (all stocks and assets sold to pay debts, no longer in the game), an insulting I.Q. popup.
6. Afterwards: balance sheet all zero, entity box "...OUT...", transactions 0, quote box "YOU ARE BANKRUPT!". Headlines: fired as CEO, leaves Wall Street in rags, the lending bank takes a bad debt loss on the loan.

Not watched: the Yes answers to the two questions, and a game with more than one human player.

### In the desk
`dsr_solvency` in `ops/dsr_core.h` runs after every price move. Debt past the credit line sells shares (largest holding first), then goods, bonds and options. Net worth below zero clears everything, charges the loss to the lending bank, removes the chief executive office and marks the player out; only looking, saving, opening and a new game work after that. Differences: the desk does not ask the two questions, its sale order is its own, its futures have no expiry or delivery, and its words are its own. Tests: cases `forced-sale` and `bankrupt` in `dsr_market.pdl`.

## Estimated tax and refunds (2026-12-27: from jb and the game's text, not watched)

jb: estimated tax is taken each quarter, an emergency refund can come when you are near bankrupt, and overpaying is refunded at year end. The game's text has: a quarter skipped when you cannot pay or none required, a year-end payment or refund, "emergency refund of prepaid income taxes", and a dialog to prepay an amount yourself.

In the desk: each quarter pays the tax on the year so far less what is prepaid (US estimated tax, simplified); year end settles; going past the credit line returns the prepaid amount before anything is sold (the game's rule, not US law; anything still owed is billed at year end). Not built: the prepay-it-yourself dialog, the tax liability screen, wealth tax.

### Real US rules, searched 2026-12-27

- Individuals pay estimates April 15, June 15, September 15 and January 15 of the next year. https://www.kiplinger.com/taxes/tax-deadline/602538/when-estimated-tax-payments-due
- No penalty if paid in 90% of this year's tax, or 100% of last year's (110% above $150,000 AGI); uneven income may use the annualized method. https://www.irs.gov/faqs/estimated-tax and https://www.irs.gov/instructions/i2210
- A quick refund of overpaid estimates exists only for corporations (Form 4466), after the tax year ends. https://www.irs.gov/instructions/i4466
- Individuals get an overpayment back after filing the return; the search found no early refund for them (no IRS page saying so was opened).

So the desk differs: it pays at the end of months 3, 6 and 9 and settles at month 12, charges no underpayment penalty, and its emergency refund is the game's rule.
