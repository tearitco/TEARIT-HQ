# These wallets are PUBLIC (owner, 2026-12-31)
`house` and `jb` belong to the house's made-up chain. Treat both as public: anyone can read them. (Password hashes are removed here.)
Rules the owner set: **watch them**, and **require multi-signature for anything serious**.

## What is built (2026-12-31)
- **Watch**: `ops/chain_watch_op.c`, list in `../watch.pdl` (house, jb). `chain_watch_op once` compares each balance and ledger-row count with the last snapshot and appends an `ALERT` row to `net/watch_alerts.txt` (capped, archive kept) and one short line to `net/watch_last_line.txt` for the voice side. Read-only on the chain. The voice wiring is NOT built: the line is written, nothing speaks it yet.
- **Multisig**: `ops/multisig_op.c`, rules in `../multisig.pdl`. A TX or escrow LOCK FROM house or jb above the threshold is HELD until `required` distinct listed signers sign it (Ed25519 via `sig_op`, the same keys as wallet.txt `pubkey=`). Both the send path (`chain_send`) and the miner (every pending line) call the one op, so a hand-written line cannot skip the hold. Harness case `chain_multisig` (48 checks, all green).
- **PLACEHOLDER**: the threshold (10000 millicones, one block reward) and `required=2` are not owner-decided, and `signers=` is EMPTY, so every transfer above the threshold from house or jb is held until the owner names the signers and their keys (kept outside the repo).

## Not built
Voice speaking of the alert line; LOCK gating is tested only by compile (the escrow case does not drive it); the alert-file cap path is not driven by a test; signature approvals do not travel between nodes except inside the TX line itself.
