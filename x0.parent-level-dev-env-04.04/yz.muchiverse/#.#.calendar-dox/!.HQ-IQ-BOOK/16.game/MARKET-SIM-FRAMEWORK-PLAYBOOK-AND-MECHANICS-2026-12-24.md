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

UNKNOWN: how near book value jb still buys; what tells jb to sell; selling costs and taxes; how fast a price returns toward book value.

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
