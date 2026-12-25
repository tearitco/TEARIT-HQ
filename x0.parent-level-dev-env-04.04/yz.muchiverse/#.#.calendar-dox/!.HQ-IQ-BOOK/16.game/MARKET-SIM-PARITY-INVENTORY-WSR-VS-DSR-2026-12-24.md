# Market game: what Wall Street Raider does that Desk Street Raider does not (first pass, 2026-12-24)

Written by tomo with jb. Source: jb's own running copy of Wall Street Raider 7.83 on Windows, watched and clicked through; `&.hq-apps/dsr` read in code and seen running. In our own words.
Goal (jb): learn the familiar game's mechanics as a starting foundation, then build our own, fuller market simulation. **Ours has its own name, companies, art and wording; nothing is copied from the original's text, art or data.**

## The one big difference
Desk Street Raider is a display only. Every button, menu and tab is `action="void"`, and its numbers are fixed rows in `dsr/state/dsr_state.pdl` published by `dsr_manager.c`. So every behaviour below is missing from it, including the ones that have a button.

## How sure each row is
SEEN = opened in the original on 2026-12-24. LABEL = only the button or menu entry was seen; what it does is not yet checked. DSR column: "button" = a button exists and does nothing; "shows" = a fixed number is displayed; "no" = nothing.

| Area | What the original offers | Original | DSR |
|---|---|---|---|
| Who you act as | switch between player and any company you control; the screen follows the active one | SEEN | shows one |
| Time | a date, an end year, a limited number of transactions per turn, end turn, automatic play | SEEN (controls) | turn number, button |
| Balance sheet | cash, other assets, total assets, debt, net worth, line of credit | SEEN | shows cash only |
| Economy | stock index, long and short rates, prime rate, GDP growth | SEEN | no |
| Commodities | oil, gold, silver, wheat, corn spot prices | SEEN | no |
| News | a running list of market events made by other players and companies, plus a price ticker | SEEN | one fixed line |
| Watch list | a live quote list you add to, select from, fill and clear | SEEN | button |
| Industries | companies grouped by industry, chosen from a list | SEEN (selector) | no |
| Advice | trading screens carry suggestions, buying power and a credit rating | SEEN | no |
| Stock | buy, sell, sell short | SEEN | one button |
| Bonds | company bonds bought and sold; government bonds traded | SEEN | no |
| Options | calls and puts, each bought or sold | SEEN | button |
| Futures and commodities | two separate trading screens | SEEN (buttons) | button (futures) |
| Management | take or give up the top job at a company you control; pay comes with it | SEEN | button |
| Research report | written summary of a company: earnings, forecast, largest holding, industry outlook, growth; printable | SEEN | button |
| Other reports | financial profile, earnings report, shareholder list, portfolio, options held, futures held, my companies, saved search results | LABEL | buttons for most |
| Financing, other transactions, misc menu | further screens | LABEL (did not open in this pass) | buttons |
| Lawsuits and law firm | companies sue each other (seen in news); you pick a law firm | SEEN (news), LABEL (setting) | no |
| Company actions by rivals | tender offers, private share sales, stakes bought and sold (seen in news) | SEEN (news) | no |
| Charts | price charts in two sizes | LABEL | button |
| Game file | restart, open, save, save as, autosave | LABEL | no |
| Choices | currency, ticker speed, popups, exercise options, physical delivery, repay loans from spare cash, cheat mode, autopilot | LABEL | no |
| Extras | high scores, a customizer, help, tutorial | LABEL | help tab only |

## Not yet compared
- The rules behind each number (price movement, interest, earnings, taxes, mergers, bankruptcy): need play over many turns.
- `014.wsr-pal`, our other port: its status note reports a working weighted price formula for one company, and it has ops for trades, loans, IPO, merger and derivatives. None run or checked here.
- `@.apps/desk-street-raider` notes (same area), not read in this pass.

## Learned by playing a new game (2026-12-24, evening)

- New game: 2 to 5 players, human or computer, with starting money, length in years and a difficulty level. A computer player may move first.
- Time keeps passing while the ticker runs, not only at end of turn. Each turn allows a limited number of transactions.
- Choosing a company: type its symbol and press Go; the industry and watch list follow.
- Buying: you choose a percentage of the company, not a number of shares; it shows the most you can afford, warns that your own buying raises the price, and asks to confirm. Past 5% of a company, a public offer to all holders at a higher price is required.
- Selling starts from your portfolio list, where you pick the holding.
- A person (not a company) can, under financing, start a new company or put more money into one. Other financing needs a company you control.
- Since the first pass, our toy gained: buy, sell, next company, start over (a ledger, four made-up companies, fixed prices).

## How jb plays it, and what our game needs for that (2026-12-24)

jb's way, as told to tomo:
1. Search all companies for ones trading near book value per share, buy, and sell again quickly.
2. Buy commodities and bonds low, sell high: they move in cycles.
3. That money usually gets far enough to start a bank.
4. Start a company of your own and buy other companies through it, even on credit. It is soon valued higher and can be flipped: a private share offer, then more sales.

So our game needs: a company search with filters (price against book value first); book value per share; prices that move, with cycles in commodities and bonds; a credit line; founding a company; a company owning companies; private share offers; banks.

Tried by tomo (one turn): a database search exists under the general research screen, with tick-box filters and a clickable result list. A buy larger than the cash offers to borrow on a credit line and warns about the rating. End turn hands play to the computer and stops the ticker.
