# NAND logic: the teaching path, and the proof for each step (2026-12-01)

One gate type builds everything. Each step below is a netlist in `@.apps/nand-logic/netlists/` and a harness case that can fail. Every number is checked, not claimed. Labels: **RAN** = the case passed with the output seen.

| Step | What a learner sees | Netlist | Proof (harness case) |
|---|---|---|---|
| 1. NAND | out = NOT(a AND b): the only gate | `nand_sim` (op) | `nand_logic` (19 checks: NOT, AND, OR, XOR truth tables; SR latch set and reset) |
| 2. NOT | a NAND with both inputs tied together | `not.pdl` | `nand_logic` |
| 3. AND, OR, XOR | NOT of NAND; OR from NANDs of the inverted inputs; XOR from four NANDs | `and.pdl`, `or.pdl`, `xor.pdl` | `nand_logic` (all four input rows) |
| 4. Reuse from HDL0 | the HDL0 XOR tape converts to a netlist and gives the same table | `tapes/xor_hdl0_tape.txt` + `tape_to_netlist` (op) | `fulladder` (tape converts; XOR(0,1)=1, XOR(1,1)=0) |
| 5. Full adder | two half adders and a carry: sum and carry-out for 8 rows | `fulladd.pdl` | `fulladder` (8 of 8 rows against the HDL0 table `full_adder_TT.txt`) |
| 6. Memory | a loop of NANDs holds a value: an SR latch, then a gated D latch (holds while En=0, follows D while En=1) | `dlatch.pdl` | `nand_latch` (8 checks, negative control: remove the reset gate, the hold fails) |
| 7. Clock | two latches on one clock: a flip-flop changes only when the clock falls | `dff.pdl` | `dff` (10 checks over four half-cycles, negative control) |
| 8. Next: the elevator | a three-floor controller from the flip-flop state | NOT YET BUILT | planned: a truth table of the next-floor logic; then a museum page |

## Findings a learner should see (RAN)
- **The HDL0 playground latch does not hold.** `playground/x/gate_d_latch]grok.txt`, hand-converted to `dlatch_playground.pdl`: with En=0 it goes to 1 whatever was stored. Recorded in the `nand_latch` case, so it is not reused.
- **Starting a loop from zeros is a false set pulse.** The first version of the evaluator let the zero-start set the latch. The fix: hold the stored value while the gates settle, then release it (see `nand_sim`).

## What is NOT claimed
- No elevator yet, no clock daemon, no state across a real tick of the game (state is fed in by the case).
- The evaluator is pure: state is passed in, not stored by the op. Storing it belongs to the ledger (NO-GHOST-DATA rule), and that is the next design step.
