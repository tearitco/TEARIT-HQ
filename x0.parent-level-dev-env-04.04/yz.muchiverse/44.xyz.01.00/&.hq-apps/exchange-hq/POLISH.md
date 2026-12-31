# Exchange: what is still rough (2026-12-30). JB has not been asked to test it.

## Blocks the owner's test
- [ ] Other machines cannot connect. Only the design exists (DESIGN.md); accounts have passwords, not signing keys yet.
- [ ] No soldiers have used it as customers yet.
- [ ] One window per package folder: two people cannot sit at it at once on one machine.
- [ ] No review by the Boss.

## A stranger would trip on
- [ ] One typed line per action ("coin amount rate days"); no separate boxes.
- [ ] A button or field takes a click then Enter (or a second click): house behaviour, not said on screen.
- [ ] The password shows while typed. Stored as unsalted SHA-256. It is passed to the chain programs as an argument (visible to other users of the machine).
- [ ] Hint text and tables are small; long lists stop at the window edge (no scrolling on Lending or Help).
- [ ] Sidebar says "avg 0.0600 (pref)" and "fee income"; the footer still shows paper-ledger buttons (mined, chart, refresh).
- [ ] No history screen of your own deposits, withdrawals and fills.
- [ ] No confirm step for cancel, unlend, unborrow (they only free your own coins).

## Money rules to decide
- [ ] No margin call: if the price falls during a loan, collateral can be worth less than the debt.
- [ ] Default pays the lender in the OTHER coin.
- [ ] The average price sizes collateral and can be pushed by two accounts trading with each other (only the price band limits it).
- [ ] No minimum loan time: interest runs by the second.
- [ ] The operator account is whoever the host creates with XCH_OPERATOR=1.

## Under the hood
- [ ] Ledgers and chains only grow; no cap or compaction yet (house rule asks for one).
- [ ] Every refresh reads whole ledgers; not measured at size. Limits: 30000 orders, 60000 fills, 4000 loans, 400 tickets.
- [ ] CPU cost of the open window not measured.
- [ ] Linux only (fork, flock); not built on Windows.
- [ ] A crash between a fill row and the next row of the same order leaves the rest resting; it is not re-matched until someone else trades.
