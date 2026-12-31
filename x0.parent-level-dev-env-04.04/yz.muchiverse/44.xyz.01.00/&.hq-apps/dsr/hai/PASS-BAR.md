# Pass bar for "hai learned to play" (written 2026-12-30, BEFORE training)
- Held-out games: seeds 900000 to 900039, 36 months, 10,000 dollars. Training never uses them.
- Pass: trained hai's median growth a year beats (a) untrained hai and (b) bargain, the plainest single strategy, on those games, with 0 rules broken.
- Controls run beside it: untrained hai (hai/untrained.pdl) and dice (random).
- A fail is reported as a fail; the weights are not re-tuned against the held-out games.
- Added before any held-out run: six training runs from the same start on different seeds; the one that does best on separate validation games (seeds 700000 to 700011) is the one tested.
