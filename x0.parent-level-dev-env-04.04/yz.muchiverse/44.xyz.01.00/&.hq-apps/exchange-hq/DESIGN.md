# Exchange HQ: design (test coins only, home network only)

## Two places for coins
- **Your wallet** is a wallet on a test chain. Coin `cones` lives on chain `xcones`, coin `mined` on chain `xmined`.
  Both are separate chains made by `chain_new`. The real cones chain is never opened.
- **Your exchange account** is what the exchange's vault wallet (`xch_vault`) holds for you.
- Deposit = `chain_send you -> xch_vault`. Withdraw = `chain_send xch_vault -> you`. The exchange mines the block.
- Loan collateral sits in chain escrow (`chain_escrow lock` from the vault, agent `xch`), refunded to the vault when the loan ends.

## Nothing is stored twice
An account balance is never written down. It is added up, every time, from:
chain transfers in and out of the vault + fills (`ledger/trades.txt`) + loans (`ledger/lend.txt`).
So a window closed between "coins sent" and "exchange noted it" loses nothing: the chain row IS the note.
Amounts are kept exact (1/10000 of a millicone), so no rounding creates or loses coins.

Locked (held but not spendable): open sell orders, open buy orders (price plus fee), open lending offers,
collateral for waiting borrow requests, collateral of running loans.

Check, at any time (`books`): vault on chain + escrow on chain = all accounts + fees.

## One authority
One machine runs the exchange and owns the `book` folder (ledgers and chains). Every command takes one
file lock on that folder, re-reads the ledgers, checks, then appends. Two requests at once are served one
after the other, so the same coins cannot be spent twice.

## Who you are
Sign in with a name and password. The password hash is the chain wallet's (`chain_create_wallet`,
`chain_login`). The name in a command comes from the signed-in window, never from what was typed.
Known gaps: the hash is unsalted SHA-256, and the password is visible on screen while typed.

## Other machines on the home network (NOT BUILT YET)
Plan, in order:
1. The host runs one small request server bound to its private address (start from the house web server
   op that Arjun is building; do not write a second one).
2. A request is `name | nonce | command | signature`. The signature is Ed25519 (`sig_op`) over
   `xch|name|nonce|command`; the public key is bound to the name at sign-up, on the host, with the password.
   The private key never leaves the client. A nonce is used once.
3. The server appends the request to the engine, under the same lock, and returns the plain answer and
   that user's view. Clients hold no ledger.
4. Host off: clients show "the exchange is not reachable, nothing was sent". Loans are settled when it
   returns, with interest stopped at the due date. A request with no answer is safe to ask again:
   the nonce makes the second copy a no-op.
Until this exists, several people can share one host machine, one window at a time.

## Lending
Person to person, by auction, one book per coin. The exchange never lends its own coins.
- An offer: coin, amount, daily rate, days, optional auto-renew. The lender's coins are locked.
- A request: coin, amount, highest daily rate (optional). Collateral in the OTHER coin is locked, sized by
  the rule `collateral_pct` at the average price on the day of asking.
- A request is filled from the cheapest offers first, then the oldest. Each part is its own loan at that
  lender's rate and days. What is left waits.
- Interest runs by the second on what is still owed. Repaying pays interest first. When nothing is owed the
  collateral comes back.
- Not repaid when the term ends: the lender gets collateral worth the debt plus `penalty_pct`; the rest
  goes back to the borrower. The lender receives the other coin.
- No early margin call: if the price falls far during a loan the collateral can be worth less than the debt.

## Customer service
Tickets with a rule table (`desk.pdl`): each rule reads one fact from the ledgers and answers, or hands
the ticket to a person. The bot has no code path that writes a money ledger or calls a chain op that moves
coins.
