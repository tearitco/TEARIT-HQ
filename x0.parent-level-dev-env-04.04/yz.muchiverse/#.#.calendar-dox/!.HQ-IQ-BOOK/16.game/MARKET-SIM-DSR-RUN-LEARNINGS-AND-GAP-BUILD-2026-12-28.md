# Desk Street Raider: what one real run taught, and the gap build (2026-12-28)

## The run
Ten of 35 game years of the classic, difficulty 4, no cheats: 1,000 M to 5,778 M, no debt, AAA.
Peak 4,677 M in October 2029, then 929 M three months later (concentration and debt).
Recording, decision log and video are outside git, in the owner's XO folder (12.Dec/dec-28/1.wsr-run).

## Lessons for play (and for our version)
- Debt turned a fall into a collapse.
- Read the next quarter and the industry projection, not only the past.
- Control costs about 15% going in and about 9% coming out.
- A company of your own can borrow and take risk instead of you.

## How the classic works out its industry projection
From static reading of the program (rules in our words; nothing of its code is kept here).
- PROVEN: capacity is the sum of the industry's business assets; demand is one pool per industry; the gap
  between them raises or lowers every member's return. Six months ahead grows both by half their yearly rate.
- PROVEN: projected share = own projected assets / projected capacity. Projected pre-tax return is a hidden
  base return plus the gap bonus plus a small share bonus, less R&D or marketing spending.
- LIKELY: spending costs now and moves the base return later; fast growth costs return.
- Not traced: price to net worth, rating and yield columns; how the base return drifts; commodity links.

Follow-up worth doing: an industry demand and capacity model in the desk. We do not have one.

## Built from the run's gaps (all numbers ours unless said)
Typed amounts; 66 companies (40 new, invented names); world news events (events.pdl) that act through rates,
commodity prices, company earnings, bank loans and the government budget; corporate and capital gains rates
that change with the deficit; takeover bids for your company with a vote; a confirm step when an order moves
the price; automatic stock splits; company hedging with commodities; a 6-month industry projection report.
Turn events off with EVENTS | 0 and bids with BIDS | 0 in companies.pdl.

## Still different or unchecked
- Demand and capacity built (later the same day); still no marketing or capacity columns.
- Tender premium is 5 to 15% by size (the help file's range), not the flat 15% seen in one play.
- The old `buy` verb and a company's own buy order can still take more than 5% without a tender.
- Rankings show the top eight. (Sell Stock, loan and search lists now have a More button.)
- A company can still reach a book value of 0.01 with no bankruptcy for it. Insurers now raise premiums as rates fall (games with DEMAND|1), which removes the commonest cause seen.
- (Fixed: New Game now clears old headlines.)

## Later the same day (2026-12-28)

Typed orders (Buy, Sell, Borrow, Repay boxes: verbs tbuy, tsell, tborrow, trepay). Carbon and holding company
taxes, new taxes on capital at level 4 only. Industry demand pools (DEMAND|1 in a new game ledger; DEMAND | 0 in
companies.pdl turns it off). Over 20 game years capacity stayed within 97 to 100 percent of demand.
