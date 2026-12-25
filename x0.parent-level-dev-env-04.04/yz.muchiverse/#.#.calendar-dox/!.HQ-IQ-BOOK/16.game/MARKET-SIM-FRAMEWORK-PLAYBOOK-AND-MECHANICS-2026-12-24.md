# Market game framework: jb's way of playing, and the mechanics it needs

Living document. Written by tomo, 2026-12-24. Our own game, with its own name, companies, art and wording. Nothing here is copied from another game's text or data.

Each line is marked so nobody mistakes a guess for a fact:

- **TOLD**: jb said it.
- **SEEN**: tomo watched it happen while playing.
- **PROPOSED**: tomo's design idea. Not agreed yet.
- **UNKNOWN**: nobody has checked. Do not build on it.

## 1. The loop, in order (TOLD)

| Stage | What the player does | Why |
|---|---|---|
| A. Bargain flips | Search every company for prices near book value per share, buy, sell again quickly | Fast early money |
| B. Cycles | Buy commodities and bonds low, sell high | Both move in cycles |
| C. Bank | Start a bank once A and B have paid enough | A lasting base |
| D. Startup | Found your own company and buy companies through it, even on credit | It is soon valued higher |
| E. Flip the startup | Private offer of shares, then further sales | Turns the higher value into cash |

jb finds these the most interesting parts and wants them built first, nuances included.

## 2. Stage A: bargain flips

Process:

1. Open the company database search (SEEN: under the general research screen).
2. Tick filters. SEEN filters: high return on equity; low price to earnings; price below a percent of net worth; dividend yield; market value range; earnings growth next quarter and over past years; management rating; credit rating; analyst rating; industry demand improving; hide non-traded; has bonds. Each has an editable limit.
3. Show results: a list with industry; a count of matches; click one to make it the active company.
4. Read its research pages (SEEN as buttons: research report, financial profile, earnings report, shareholders, holdings, credit, industry summary and projection, tax basis, options, futures, commodities).
5. Buy a percentage of the company.
6. Later, sell from the portfolio list.

Nuances SEEN:

- You buy a percent of the company, not a share count. The box shows the most you can afford.
- Your own buying pushes the average price above the quoted one. The confirm step states both.
- Past 5 percent, a public offer to all holders at a higher price is required.
- If cash is short, borrowing on a credit line is offered, with a warning that the credit rating may drop.
- With the price-below-net-worth filter at 95 percent, 153 companies matched in one new game.
- A bought position was about break even one turn later. A flip is not instant.

TOLD, when to sell: on a sudden bump, do not hope for more than a 10 to 100 percent rise; the price can also fall, so act on it. It is better to move on and find a new flip than to hold out for more.

PROPOSED for our game: price bumps mostly in that range, able to reverse, so waiting too long costs money.

UNKNOWN: how near book value jb still buys; selling costs and taxes; how fast a price returns toward book value.

## 3. Stage B: commodities and bonds

SEEN: the main screen always shows spot prices (oil, gold, silver, wheat, corn), long and short bond rates, prime rate, a stock index and growth. They change while time runs. Buying bonds and trading commodities and futures are buttons in the buy and sell menu.

TOLD: they are cyclical; buy low, sell high.

UNKNOWN: cycle length and size; how rates move bond prices; storage or margin costs; which of spot or futures jb uses.

## 4. Stage C: the bank

UNKNOWN beyond TOLD: how a bank is started, the money needed, what it earns, what it can lend to your own companies.

## 5. Stage D and E: startup, buy-ups, flip

SEEN: a person can start a new company or add capital from the financing menu. Other financing needs a company you control.

TOLD: the startup buys companies, on credit if need be; it is quickly valued higher; a private offer and more sales realise the gain.

UNKNOWN: how much to put in; which industry; when to make the offer; how the value is computed; limits on borrowing; what happens on default.

## 6. Turns, time and other players

- SEEN: a new game asks for player count, each human or computer, starting money, length in years, difficulty.
- SEEN: time runs while the ticker runs; each turn allows a few transactions; ending the turn hands play to the computer and stops the ticker.
- SEEN: news arrives constantly (earnings, mergers, lawsuits, bankruptcies, rivals trading), some as pop-ups.
- UNKNOWN: how rivals decide; how news changes prices.

## 7. What our game needs (PROPOSED)

House rules apply: C ops, `.pdl` data files, the ledger is the only authority, state is a replay of it.

| Piece | Holds | Needed by stage |
|---|---|---|
| company | name, ticker, industry, shares, book value per share, earnings, credit rating, price | A, D |
| search | a filter set read from a `.pdl` file, returning matching tickers | A |
| holding | owner (person or company), ticker, shares, cost | A, D |
| loan | borrower, amount, rate, rating effect | A, D |
| commodity and bond | price, cycle phase, length, swing | B |
| bank | owner, deposits, loans | C |
| startup | founder, capital, holdings, computed value | D |
| offer | company, shares offered, price, buyers | E |
| clock | date, turns, transactions left | all |

Ledger rows to add to today's NEW, PICK, BUY, SELL (PROPOSED): `TICK|date`, `BORROW|who|cents|rate`, `REPAY|who|cents`, `FOUND|who|company|cents`, `OFFER|company|shares|cents`. Price movement must come from a stored seed, so a replay gives the same prices.

## 8. Build order (PROPOSED)

1. Book value per share and a search by price against it.
2. Time and price movement from a seed. Without this nothing can be flipped.
3. Buy by percent, price impact, selling from a portfolio list.
4. Credit line and rating.
5. Commodity and bond cycles.
6. Founding a company, company owning companies.
7. Valuation and private offer.
8. Bank.
9. A computer rival.

Already built: four made-up companies at fixed prices, buy, sell, next company, start over (`&.hq-apps/dsr`).

## 9. Open questions for jb

1. How far under or over book value do you still buy, and what else do you check?
2. What tells you to sell a flip?
3. Startup: how much do you put in, which industry, and when do you make the private offer?
4. Bank: when is it worth starting, and what do you do with it?

## 10. Evidence still to collect

- jb's saved games (01, 10, 20, 40, 50 are one game in sequence; no 30 was found): net worth, holdings, companies owned, bank and startup at each point.
- Play through: selling, bonds, commodities, starting a company, private offer, bank.

## 11. What jb's saved games show (SEEN, 2026-12-24)

Read from saves 1, 10, 20, 40 and 50, loaded and never saved over. No save 30 was found. The clock kept running while reading, so figures moved a little. Money is in millions of dollars. Settings in this game: difficulty 4 of 4, autopilot on, autosave off. The Settings menu shows a cheat mode as on, but jb never cheats (TOLD).

| Save | Game date | jb's net worth | Debt | Own startup "TEARIT CO" |
|---|---|---|---|---|
| 10 | Aug 2067 | 20,662,125 | 1,366,214 | not in the list of controlled companies |
| 20 | Aug 2067 | 20,869,688 (chart) | about 1,349,500 | not checked |
| 1 | May 2074 | 35,704,205 | 0 | yes |
| 40 | Aug 2076 | 40,301,645 | 0 | yes |
| 50 | Mar 2088 | 69,894,679 | 14,368,801 | yes |

By date the order is 10 and 20, then 1, 40, 50.

The startup over time:

| | 2074 | 2076 | 2088 |
|---|---|---|---|
| Cash | 5,520,488 | 3,036,690 | 6,435,421 |
| Stakes in other companies | 84,691 | 323,798 | 1,866,517 |
| Total assets | 5,779,469 | 3,531,478 | 8,852,435 |
| jb's ownership | 100% | not checked | 54% (another holder 26%, public 20%) |

In 2088: book value per share 35.00 against a price of 53.25 (about 1.5 times book); 250,000 million shares; no bank loan and no bonds. Earnings per share went -0.50, -0.77, 0.32, 1.03 over 2084 to 2087.

Stakes seen inside the startup: large majorities (77% to 100%) beside smaller ones (19%, 29%). In 2076 it also held futures and a commodity margin account.

What this adds to the design:

- A company is a player in its own right: cash, stakes, futures, commodities, loans, its own price and book value.
- Ownership can be shared between the founder, other companies and the public.
- Price can sit well above book value. That gap is what a founder sells into.
- Control can be lost: on loading save 1, a rival bank took voting control of several of jb's companies as time ran.
- A net worth history chart (five years, monthly) is part of how progress is read.

UNKNOWN: how the startup was funded, and when or how its shares were sold.

## 12. A flip and a bond buy, played by tomo (SEEN, 2026-12-24)

New game: one computer player, 1,000 million starting cash, difficulty 2.

Flip:

1. Search for price under 70 percent of net worth: no matches. At 90 percent: 6 matches.
2. Read the financial profile. Daiwa Securities: book value per share 29.65, price 21.78 (73 percent), but it had lost money four years running.
3. Bought 5 percent at about 23.10 a share (about 462 million).
4. Within days another company (Itochu) controlled it and the price jumped.
5. Sold all 5 percent: about 706 million net, gain 244 million, 53 percent. A capital gains tax warning comes before the sale (up to 34 million).
6. The price was higher again (about 42) a little later, then slipped back.

Another cheap one, Asahi Brewing, went from 31.5 to above 50 in the same stretch. A cheap stock being a takeover target is one source of the bump.

Government bonds: a long and a short bond, each can be bought or sold, chosen by face amount. The long bond cost 87.69 per 100 face with the long rate near 7 percent. The most you may buy counts cash plus credit.

The buy and sell menu also shows buying power (cash plus credit line) and the credit rating, and offers short selling, corporate bonds, calls, puts, futures and commodities.

For our game: takeover events that lift cheap companies; a tax on gains; bonds priced against interest rates.

UNKNOWN still: founding a company (the financing menu did not open this session), commodities, the bank.

## 13. Counterparties at very large size (TOLD, 2026-12-24)

With trillions, jb sometimes cannot find a counterparty for an options or futures trade. jb finds this interesting and a realistic nuance.

jb's idea: our simulation may solve it later, when it expands to many planets.

PROPOSED: each derivative market has a finite depth, supplied by the other participants. An order beyond it fills only partly or not at all. New markets (more planets, more participants) add depth.

## 14. Founding a company, as played (SEEN, 2026-12-24)

Where: Financing menu, start up a new company.

Rules the game states:

- At least 100 million of capital; 1,000 million for a bank or insurance company.
- Start-up costs are up to 10 percent of the money put in, capped at 25 million for a holding or trading company, 100 million for an industrial one, 200 million for a bank or insurer. They are written off in the first quarter, so expect an early loss.
- The founder owns 100 percent.

Steps: choose the industry, enter the capital (the box offers cash plus credit), keep or edit the name and symbol, keep or change the country of incorporation.

Result: 300 million put into office equipment (the industry of jb's TEARIT CO) gave start-up costs of 30, equity 270 (cash 75.6, working capital 21.6, business assets 172.8), 50 million shares, book value 5.40 per share, a market price of 5.96 (1.10 times book) and its own credit line of 270.

That is the first step of jb's loop: the new company is priced above its book value almost at once, and it can borrow and buy in its own name.

Also seen: founding used the turn's last transaction, so the computer player moved; it founded a holding company of its own, took control of it and made itself chief executive.

This settles part of section 5: how to found one and what it costs. UNKNOWN still: buying with it, the private offer, the bank in practice, commodities.

## 15. Buying with the startup, then a private offer (SEEN, 2026-12-24)

Buying: with the company as the active entity, Buy Stock buys in its name. It put about 217 million into 3 percent of a publisher (Ziff-Davis), borrowing 140 million on its own credit line. The game warned that debt to equity would go from 0 to 0.52 and the rating from AA to BBB.

Private offer: Financing, private stock offering. It asks whether to sell to yourself or a company you control; answering no lets brokers find an unrelated investor. The range offered was 2.5 to 12.5 million new shares (5 to 25 percent of the 50 million outstanding). Selling 12.5 million gave an investor company 20 percent and raised 81 million.

| | At founding | After buying and the offer |
|---|---|---|
| Equity | 270 | 368 |
| Shares (million) | 50 | 62.5 |
| Book value per share | 5.40 | 5.89 |
| Market price | 5.96 | 7.06 |
| Price over book | 1.10 | 1.20 |
| Founder's share | 100% | 80% |

The founder put in 300; 50 million shares at 7.06 are about 353 a few days later. This is jb's step D into step E.

Care needed: Taxable liquidation sits on the same menu. It closes the company and asks to confirm first.

## 16. Running the company as its chief (SEEN, 2026-12-24)

jb's instruction: use Management to become chief executive, change the dividend, and set research, marketing and capital expansion.

| Control | What it asked | Set to | What the game said |
|---|---|---|---|
| Elect me as CEO | nothing | elected | salary about 0.20 million a year plus about 0.20 bonus, paid to the player |
| Set dividend payout | amount per share, range 0 to 0.69, was 0 | 0.10 | annual payout set |
| Set productivity spending | percent of sales on research and development, 0 to 30 | 8 | percent of revenue changed |
| Set growth rate | growth in capital assets, -10 to 60 percent, was 0 | 15 | capital spending growth changed |

For this office equipment company no marketing box appeared. The game says the choices depend on the industry, so marketing probably belongs to other industries (not checked).

Price around these changes moved between 6.97 and 7.06. No clear effect yet: research and capital spending should show over later quarters (estimate).

For our game: industry decides which levers a chief has; each lever has a range; effects arrive with later earnings.

Company management and R&D, with WSR Preferred and the WU sim as references: [the plan](MARKET-SIM-COMPANY-MANAGEMENT-AND-RND-PLAN-2026-12-24.md).

## 17. No cheats, but crime (TOLD, 2026-12-24)

jb: never cheats and does not want cheat features. The game will have crime, "but not like that".

PROPOSED reading (not confirmed): crime is a move inside the rules, with cost, risk of being caught and consequences. Never a button that hands out money or secrets for free.

TOLD, more precisely: like GTA's jail, plus "my lawyer" and lawsuits.

PROPOSED pieces: an offence record; a chance of being caught; arrest and jail that costs time (turns) and limits what you can do; a lawyer you hire, whose quality and fee change the odds and the sentence; lawsuits filed by and against companies and players, ending in settlement, fine or judgment. The played game already has a law firm setting, harassing lawsuits, antitrust suits and news of rulings to learn from (SEEN).

## 18. Governments (TOLD, 2026-12-24)

Civ-like governments, with elections and tech trees for governments.

PROPOSED: a government is a player with a treasury, taxes, laws and courts (which decide section 17's cases), leaders chosen by election, and a tech tree that changes what laws and industries are possible. Companies and players feel it through tax, regulation and antitrust.

Already in the house to build on: `CIV-RPGCE-DESIGN.md`, `CIV-SNES-2D-AND-3D-PLAN-2026-11-27.md`, the civ rules drafts on research and diplomacy (their names say not read in full), and the `gov_*` pieces and `tax_loop` in WSR Preferred. Not re-read for this note.

## 19. Wars (TOLD, 2026-12-24, for later)

There will be wars. jb: save that for later. Not designed.

## 20. Commodities as a player (SEEN, 2026-12-24)

Route: Select Player, Buy / Sell, Trade Commodities. Five goods: crude oil, gold, silver, wheat, corn. Choosing one gives Buy, Sell, Re-select, Positions, and a switch between physical and futures.

Physical gold: bought in units of 10,000 ounces. The box said what could be afforded (116 units). 10 units at 1,162.63 an ounce plus 1% dealer commission cost 117.43 million. 43.9 million of it was borrowed on the credit line after a warning about debt to equity (0.00 to 0.03, rating unchanged). Holding it costs storage of 1.00 an ounce a year plus insurance of 3% of value a year, charged monthly.

So 100,000 ounces cost about 3.6 million a year to hold (estimate from those rates), about 3% of the purchase. Gold must rise by more than that, plus commissions and loan interest, to pay.

Futures mode adds Sell Short and Cover Short. No futures trade was made.

For our game: physical goods carry monthly holding costs and a dealer spread; futures allow short positions.

## 21. Why the prices feel real (TOLD, 2026-12-24)

jb (who holds an MBA, with macro and micro economics) says the played game's commodities tie to real historical highs and lows, move cyclically with bond yields, food prices and momentum, and seem to have supply and demand driven by real needs. That is why jb likes it. This is jb's observation; the game's internal rules have not been seen.

PROPOSED for our market: each good has
1. a long-run range taken from public historical price series (our own data work, with sources recorded);
2. demand from real needs in the world (people eat grain, industry burns oil and uses silver);
3. supply from producers with capacity that takes time to change, plus shocks such as weather and war;
4. links to interest rates and bond yields (holding cost and alternative return) and between food goods;
5. a momentum part that pushes a trend further, and a pull back toward the range.

The price comes out of these, replayable from the ledger. A player who knows economics should be able to reason about it.

## 22. Order of work, and surprises (TOLD, 2026-12-24)

jb: which signal matters depends on how cash needs to be made; also dividends, cash flow, bond timing and lots of practice. jb wants a real challenge and to foresee things before trading in real life. The played sim never showed oil collapsing as it did in real life. Later: a richer sim built on simulated reality. **First: this foundation.**

Real case to design for: in April 2020 a US oil futures contract settled below zero, as storage filled and holders had to get out before delivery.

PROPOSED, so that can happen without being scripted: storage with a limited capacity and a rising price, futures that expire with delivery, and no floor at zero on a delivery contract. The same rule pattern (a physical limit meeting a deadline) covers other squeezes. A sim can train for surprises; it cannot promise to predict real markets.
