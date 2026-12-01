# Copied HDL0 data (2026-12-01), read-only reference
Source: `RVLV_EMUL/0.hdl0+prisc-bootstrap/0.🧿️halo.c_spx=HDLb0]☮️]ff6/`. Copied, not edited. The tapes are 16-bit words, four per NAND (opcode, out, A, B); see `tape_to_netlist`.
- `nand_only.txt`: one NAND instruction (the tape format example).
- `xor_chip.txt`: `xo_chips/xor]a0.txt`, the 4-NAND XOR tape. Converts to `xor_hdl0_tape.txt` equivalent (tested in `fulladder`).
- `gate_d_latch_playground.txt`: `playground/x/gate_d_latch]grok.txt`. DOES NOT HOLD (tested in `nand_latch`). Fixed version: `gate_d_latch_fixed.txt`.
- `full_adder_TT.txt`: the full-adder truth table (tested in `fulladder`).
- `flip_flop_d_auto.txt`: not converted yet (the next step may use it).
