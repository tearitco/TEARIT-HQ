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
| 8. Table to NAND | write the rule as a truth table; `tt_to_nand` builds the NAND netlist | `tt_to_nand` (op), `elevator3_table.txt` | `elevator3` (80 checks: all 24 table rows, a 3-tick trip, a sabotage control) |
| 9. Elevator | a three-floor controller: stop at a call, else go up toward a call above, else down | `elevator3.pdl` (generated) | `elevator3`. NOT YET: the floor is fed back by the caller, not stored by a ledger; the museum page is not built |
| 10. Fixed latch in HDL0 form | the playground latch fixed with NOT D, written as a tape | `tapes/hdl0/gate_d_latch_fixed.txt` | `nand_latch` (hdl0 latch tape fixed: 14 checks in the case) |

## Findings a learner should see (RAN)
- The HDL0 playground latch was fixed in HDL0 form: it lacked NOT D. The fixed tape holds and follows (`tapes/hdl0/gate_d_latch_fixed.txt`); the original is kept in `tapes/hdl0/gate_d_latch_playground.txt` unchanged.
- Net names must not clash: the synthesizer first named its internal nets n1, n2, ..., which clashed with the output names n1 and n0 of the elevator, and gave a wrong row. Fixed by a prefix (int_).
- **The HDL0 playground latch does not hold.** `playground/x/gate_d_latch]grok.txt`, hand-converted to `dlatch_playground.pdl`: with En=0 it goes to 1 whatever was stored. Recorded in the `nand_latch` case, so it is not reused.
- **Starting a loop from zeros is a false set pulse.** The first version of the evaluator let the zero-start set the latch. The fix: hold the stored value while the gates settle, then release it (see `nand_sim`).

## What is NOT claimed
- No elevator yet, no clock daemon, no state across a real tick of the game (state is fed in by the case).
- The evaluator is pure: state is passed in, not stored by the op. Storing it belongs to the ledger (NO-GHOST-DATA rule), and that is the next design step.
