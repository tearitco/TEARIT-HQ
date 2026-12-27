# Reference game help file: what it tells us, and the gaps in our desk (2026-12-27)

The owner gave us the official help document of the reference game (7058 lines, read in full on 2026-12-27). This is our own summary of the mechanics. The document itself is the publisher's text and is not in the repo.

**How far to trust it.** It describes what the publisher says the game does, across several versions (it mentions 5.0, 6.50, 6.60, 7.0). Where it disagrees with what we watched in the running game, the watched behaviour wins. Nothing below has been checked in the game unless it says "watched". "Desk" means our Desk Street Raider, judged from its code and menu map.

## 1. Where our desk disagreed with the help (first four rows fixed 2026-12-27)

| Topic | Help says | Desk today |
|---|---|---|
| Control | 20% or more, unless someone else holds as much or more. Holdings of you and your controlled companies add up. | Fixed: 20% and more than any computer player. |
| Quarterly estimated tax | Brings payments to 90% of the year's liability so far. | Fixed: 90%. |
| Transactions per turn | 5. While the ticker runs, one is also taken away at the middle and end of each quarter. | Fixed: one is taken at mid quarter and at quarter end. |
| Living expenses | $250,000 a quarter ($1M a year), not deductible. | Fixed: scaled to 250 cents a quarter against our 1,000,000 cents start ($250,000 against the 1,000 M our reference play started with). |
| Which actions count | Borrow, repay, splits, name change, advances and posting a sale offer are free. | Not checked verb by verb. |

## 2. Rules worth copying, by area

### Turns, time, difficulty
- A turn also ends after two and a half quarters with no transaction.
- The ticker stops when a main button is pressed and restarts when the box closes.
- Difficulty 1 to 4: higher levels raise loan rates and buy premiums, speed up repayment, add a 2% corporate prepayment penalty (levels 3 and 4), add taxes on capital (level 4), and from level 2 a wholly owned startup's stock cannot be sold to the public for years.
- A game can last up to 35 years.

### Taxes
- Players: capital gains are taxed below ordinary income; capital losses only offset gains and carry forward.
- Year end: pay the balance or get the overpayment back.
- Prepay Income Tax (Misc menu): one payment is at most the lower of cash plus credit line, or 20% of net worth. It lowers credit for a while.
- Near ruin, after other assets are sold, prepaid tax is refunded. The tax is still owed later. (Watched, and built.)
- Corporations: all gains are ordinary; interest deductible; losses carry forward and lose 10% a year.
- Dividends to a corporate owner: 30% taxable under 20% ownership, 20% taxable from 20% to 79%, none from 80%.
- Credits: 7% of new assets; 20% of research above 10% of sales.
- Level 4 only: wealth tax over $1B, corporate shares tax, carbon, holding company, oil windfall and health care taxes. None deductible.

### Credit, margin, deposits
- Cash sits as deposits at your lending bank. A failing bank can lose part of it.
- A weak bank that no player controls may freeze all lending.
- Line of credit shrinks when rates are high (levels 3 and 4).
- Buying on margin: net worth at least half the purchase, then at least a third of the margin debt.
- Options count only their in-the-money value for credit.

### Buying and selling stock
- 1% commission. Up to 5% of a company trades on the market with a small price push.
- Over 5% needs a tender offer at 5% to 15% above market, more for bigger blocks.
- Between your own entities: market price, no commission; a loss is disallowed and the old tax basis carries over.
- From an outside company: an offer of at least 10% over market. A refused seller asks more next time.
- Selling pushes the price down, more for bigger blocks.
- No short sale of a company you control.

### Short selling (players only, not built)
- The Buy/Sell menu shows "Cover Short Position" and "Sell Stock Short" for a player.
- At least 50% of the short value in net worth to open, a third to keep; below that, forced buybacks of 1% steps.
- Shorts are limited to half the public shares in total and 20% per player. Tender offers, mergers and liquidation force a cover. Bankruptcy covers at zero.

### Mergers and buybacks (not built)
- Merger: stock for stock at 5% to 100% premium. Your holdings vote for, rival holdings against, the public and neutrals by price (under 20% premium neutrals usually vote no). Government may block. Fees are spent even on failure: 20% to 80% of the estimate, by the reason.
- Greenmail: buy back from one holder at 10% or more over market.
- LBO: buy back from the public at 25% over market.

### Corporate assets
- Buy new or from another company. A holding company that buys assets enters that industry and loses its tax losses.
- Selling too much at once: cancel, sell less, or scrap at a large loss.
- For Sale Items: offers are at 95% of market (stock) or of cost (assets), no commission, and expire at quarter end or the next.

### Options
- Up to 24 months. Stock must trade between 5 and 1000. New contracts cover at most 10% of the shares and only the public float.
- A player's short option liability is at most twice net worth, and net worth must stay at least a third of it.
- Companies writing naked options need BBB and at most 25% of net worth exposed (forced buyback at 50%). Banks and insurers only write covered calls and buy back or hedge. Only players and most companies sell puts.
- On a company you control, puts held plus calls written cannot exceed the shares you own directly.
- Setting "Exercise Options": off means cash settlement at expiry.
- Player option results are capital gains or losses; company results are ordinary.
- A CEO of a company whose profits rose is granted 2-year calls quarterly: 1%, 2% if up over 15%, 3% if also over 50% owned. They vest after a year.

### Commodities and futures
- One contract: oil 10,000 barrels, gold 10,000 oz, silver 1,000,000 oz, wheat and corn 1,000,000 bushels, stock index 10,000 units.
- Futures: 5% margin plus 1% to open and 1% to close, marked to market. Opening needs BBB; a company under B is forced out.
- Limits: 10,000 contracts a trade (oil 100,000); 50,000 long and 50,000 short per commodity (oil 500,000), counted across you and your companies. Physical has the same totals.
- Physical: banks, insurers and funds cannot hold it. Monthly storage and insurance; grain also spoils. No credit rating needed.
- Settings "Make Delivery" and "Take Delivery" decide whether an expiring future moves goods or cash. Taking delivery without the money forces a sale.
- Companies in oil, metals, grain, food, transport and utilities hedge, and hedge results are operating income.

### Management
- CEO pay rises with the stock's premium over net worth. Bonus up to 5 times base for years of earnings growth over 15%, doubled at 51% ownership. One CEO job at a time.
- Change Managers costs severance; the verdict arrives quarters later.
- Growth rate may be as low as -10% a year. Insurers: faster growth means worse underwriting.
- Restructure writes off up to half the assets.
- Antitrust: likely to win over 50% market share; law firm choice (cheap, average, expensive) matters; a settlement offer comes first.

### Financing
- Startup: at least 100M (bank or insurer 1,000M); three in any two years.
- Public offering needs a few years of history; private offering to an outsider is at 95% of price, to your own entities at 100%.
- One bond issue at a time, four issues a quarter, not callable with over 10 years left; call price up to 105.
- Extraordinary dividends can be ruled a partial liquidation and fully taxed.
- Tax-free liquidation: a 100% subsidiary into a same-industry parent; assets, debts, contracts and (not for holding companies) tax losses move over.
- Taxable liquidation: sell everything, pay debts, distribute. Tax losses are lost.
- Spin-off is tax-free only for 80% or more of a subsidiary active five years.

### Banks, insurers, funds
- Banks borrow from other banks at LIBOR up to 2,000M and do not use Borrow/Repay. Sold puts and bought calls are closed to them.
- Loans can be bought at about 92% (down to 20% if in default) up to 108% for AAA.
- Call in up to half a loan; not from BBB or better companies.
- Exchange-traded funds are untaxed if they pay out 90%, lose that if anyone owns over 15%, and pay their manager 0.2% to 1% a year.

### Research and screen
- Entity Info buttons differ by entity type; a player also sees a tax estimate in the text box.
- Database Search has 11 tests (return on equity, P/E, price to net worth, yield, market cap, coming earnings, earnings growth years, management, credit, analyst rating, supply and demand) plus "public only" and "has bonds", with a live match count. Recall DB Search repeats it.
- Also: Diagram of Holdings, Who Owns What, Who's Ahead, Most Cash, Largest Tax Losses, Largest Market Cap, Market Share (20% and up), industry projection and summary, interest rates, economic statistics, last 60 headlines.
- "Select Last" swaps between the two latest active entities.
- Streaming list: 15 stocks, green up, red down, blue unchanged.
- Clicking net worth, the index, a commodity, a rate or GDP charts five years, usually with a TRADE button.
- Stock split 2 to 10 (price at least 10, not below 3 after); reverse split up to 10 (not over 100). Automatic over 1,000 or, in some cases, under 3.
- Two government bonds: long (20 years) and short (10). When the short is repaid the long becomes short and a new long is issued.

## 3. Not built in the desk (from the help)

In rough order of how often the owner's style of play would meet them:

1. Database Search: built 2026-12-27 with 8 tests and Recall. Not built: coming earnings, management, analyst rating, supply and demand, public only, market cap maximum.
2. Merger, greenmail and LBO: built 2026-12-27 in simple form (no antitrust, merger costs or neutral-holder votes).
3. Prepay Income Tax: built 2026-12-27 (fixed step, you do not choose the amount).
4. Writing options (short selling built 2026-12-27).
5. CEO bonus and executive options.
6. Name change, advance to company and recall.
7. Physical storage cost, spoilage, delivery settings.
8. Settings toggles: suppress popups and earnings reports, autosave, sweep cash to loan, autopilot.
9. Antitrust suit, law firm choice, tax-free liquidation, fund advisor fee, insurer subprime detail.
10. Who Owns What, holdings diagram, industry pages.
11. Difficulty levels and taxes on capital.

Never copy: the Cheat menu (owner's rule).

## 4. Still unknown after reading

- The startup screens and new-game questions are barely described; we still need to watch or be shown them.
- The formulas behind prices, credit ratings, CEO salary and rumor or lawsuit damage are not given. Anything we pick for those stays labelled as our own.
- It says nothing about the "sell which first?" prompts we saw near bankruptcy.

## Checked against the running game, 2026-12-27 (saved game 6, nothing saved)
- Entity Research Menu, company: Research Report, Financial Profile, Earnings Report, List Shareholders, List Portfolio, Diagram of Holdings, Credit Info, Industry Summary, Industry Projection, Tax Basis Info, List Options, List Futures Contracts, Physical Commodities.
- Entity Research Menu, player: Financial Profile, List Portfolio, Diagram of Holdings, Credit Info, Tax Basis Info, List Advances to Corps., List Options, List Futures Contracts, Physical Commodities, My Corporations.
- Misc Menu, company: Borrow Money, Repay Loan, Stock Split, Reverse Split, Name Change, Offer To Sell Stock, Offer To Sell Assets.
- Buy / Sell menu, company: Buy Stock, Sell Stock, Merger, Greenmail, LBO, Buy Corporate Assets, Sell Corporate Assets, Buy and Sell Call Options, Buy and Sell Put Options, Trade Futures, Trade Commodities.
- Settings: Ticker Speed, Currency, Cheat Mode, Select Law Firm, Suppress Popups, Suppress Earn Rept., AutoSave, Exercise Options?, Make Physical Delivery?, Take Physical Delivery?, Sweep Cash to Repay Loan?, Stock Chart Size, AutoAdd To StreamList, AutoPilot.
- Game Options: High Score, Customizer Utility, Updates, WSR Forum, Online Tutorial, Order WSR Manual, Speculator game.
- Opening a saved game first asks "Do you want to continue the last game you were playing?" with its number.

Desk now mirrors both Entity Research Menus and the indicator box (our stock index is our companies' value, 1000 at the start: our own figure). Still to mirror: Name Change, Offer To Sell Stock and Assets, Sell Corporate Assets, the Settings switches.
