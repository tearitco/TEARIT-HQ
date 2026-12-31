# HALO_EZ: a circuit simulator, our redstone (DESIGN, 2026-12-30; nothing built)

## What JB asked for
A NAND circuit simulator in the house ("circuit copy cat", after Falstad's CircuitJS1): a left sidebar of circuits you stamp, a play / "0000" binary visualizer, control arrows, a right sidebar where you talk to Cursword and a model builds circuits for you, the binary of a circuit in its context menu, card view and lines. Cursword is alone on the screen at the start. Later, in the same program: ownership diagrams, a blueprintz (event page) viewer, electricity and plumbing, 3D. "Do logic gates first."

## Already in the house (READ)
| Piece | Where | Gives us |
|---|---|---|
| NAND evaluator | `@.apps/nand-logic/ops/nand_sim.c` | netlist rows INPUT / GATE / WIRE / OUTPUT; latches; `@net=value` feeds the previous state back, so it can be stepped |
| Truth table to gates | `ops/tt_to_nand.c` | a model or a person writes a table, the op builds the circuit |
| Binary tape to gates | `ops/tape_to_netlist.c` | HALO's HDL0 form: 16-bit words, four per instruction (op, out, A, B) |
| Ready circuits | `netlists/*.pdl` | not, and, or, xor, sr, dlatch, dff, mux2, full adder, door interlock, 3-floor elevator |
| Card view and lines | `&.hq-apps/voice-light`, `&.widgits/listener` | cards on a canvas, Shift+/ lines, views y u i o p, right-click menu beside a figure |
| Possession | Cursword in My Terra | walk and stamp with the arrows |
| A terminal in a window | `&.hq-apps/cli-hq` (pty_op, vt_core, a canvas) | a sidebar that runs any terminal program |
| Cursword's brain switch | `@.apps/cursword` (installed 2026-12-30) | events / hai / haiku, a state machine, a whisper voice |

Missing: the window, part positions, stepping over time, a netlist-to-tape writer.

## The shape
- **One authority:** one `.pdl` file per circuit. The netlist rows stay exactly as `nand_sim` reads them; positions are extra rows `AT | name | x | y` (nand_sim must learn to skip them: today an unknown row is refused).
- **Digital, not analog.** CircuitJS1 solves an analog matrix; we do not need it for gates.
- **A chip is a named netlist.** The left sidebar is a list of chips (NOT, AND, OR, XOR, latch, adder ...). Stamping copies its rows with a prefix on the names. Your own circuit can be saved as a new chip.
- **Time:** a play / step / pause control. Each step runs nand_sim with the previous nets; the history is an append-only file (capped, compacted), and the binary strip shows it row by row.
- **Binary in the context menu:** `netlist_to_tape` (the reverse of the existing converter; a harness proves the round trip).
- **One scene, many projections:** schematic (wires lit when 1), cards, characters, emoji, and later 3D blocks: the redstone look. No second renderer.
- **A model proposes, the simulator judges.** Cursword turns a sentence into a truth table or netlist rows; `nand_sim` checks every row of the table before it is stamped. A model never sets a signal value.
- **Ownership diagrams** use the same editor: boxes and lines with rows `OWNS | a | b | percent`, no simulation. Blueprintz pages are a third kind of diagram, later.

## Build order (each ends in something JB can touch)
1. A window: Cursword alone on a grid; left sidebar of chips; stamp with arrows and Enter; click an input to flip it; lit wires. Chips from the existing netlists.
2. Wiring by hand (pick an output, pick an input), save and load, step / play, the binary strip and the context-menu tape.
3. Right sidebar chat with Cursword building from a truth table.
4. Card view and lines, then the other views.
5. Terminal chat ("TPMOS") in the sidebar, then ownership diagrams, blueprintz, 3D.

## The chat question (TPMOS in a sidebar)
cli-hq already draws a real terminal on a canvas, so a sidebar can run a terminal chat program in colour. It costs a second canvas and key focus between the two. Proposal: build steps 1 to 3 on today's chat panel, and make terminal chat its own small project that can then replace the panel. Haiku goes through the `claude` command line; hai runs locally; Groq needs its key and a free quota.

## Legal note
CircuitJS1 is GPL version 2 or later (`COPYING.txt`; https://github.com/pfalstad/circuitjs1). Converting its example circuit files into `.pdl` makes derived files that must stay GPL with notices. Recommended: write our own examples (gates and latches are textbook circuits) and copy only ideas (stamping, moving current dots, subcircuits). Its save format is one element per line with dump codes (AND 150, NAND 151, OR 152, NOR 153, XOR 154), if an importer is ever wanted.

## Open questions for JB
1. Stamp by walking Cursword to a spot, or also by mouse drag?
2. Should the finished chat be the terminal one, or is today's panel enough for the first version?
3. Where are the school ownership diagrams you want redrawn?

## Decided by JB, 2026-12-30: reuse Falstad's circuits, look like CircuitJS1, check parity
- Our GUI follows CircuitJS1 closely (menus of parts, stamping, lit wires, moving current dots, right-click on a part).
- Their example circuits will be reused. Converted files are derived from GPL v2-or-later work: keep them in their own folder with `COPYING.txt`, the authors' names and a "changed from" line in each file. This overrides "write our own examples" above.
- **Parity check:** CircuitJS1 is the reference. For each converted circuit, record its outputs for each input setting in the original, then a harness case requires ours to match. Circuits we cannot do digitally (transistor-level `cmos*`, `555`, filters) are listed as unsupported, not faked.
- Start set: gates, latches, flip-flops, adders, decoders from their Logic and Sequential menus.

## Greybeard's review (2026-12-30), accepted into step 1
- `nand_sim` needs an "every net" output so inner wires can light, and must report a latch as **unstable** when the last passes differ (`sr.pdl` from zero prints q 0, qn 0).
- Net names are cut at 31 characters and then silently never match: refuse or lengthen before chips are nested. Two gates driving one net: refuse.
- The binary tape is a view, not a save format (it loses names and positions).
- First slice: NOT, AND, XOR, D latch; one circuit on screen; flip inputs; wires light; a strip of 0s and 1s. Start from `@.apps/nand-logic/museum/elevator/window/`.
