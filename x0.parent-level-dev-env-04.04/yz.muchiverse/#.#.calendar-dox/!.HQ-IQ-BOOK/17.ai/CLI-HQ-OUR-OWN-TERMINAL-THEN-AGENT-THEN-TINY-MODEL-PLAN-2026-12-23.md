# cli-hq: our own terminal, then an agent loop, then a tiny model (PLAN 2026-12-23, nothing built)

**Owner's goal:** a terminal window that is OURS (opens from the 1.hq `cli` cell, renamed `cli-hq`), so any CLI agent, including Claude Code, can run inside the house, and the house can read and drive it. Later: our own chat agent (hai-dev) and a tiny trainable model in the house corpus format (MoE, trainable modules, visual hand-tuning; llama2.c / tomom as references). Owner words: "if we had the same cli, we could use Claude in it: full control through the house."

## Decisions (owner, 2026-12-23, answers to my four questions)
1. FIRST deliverable: a REAL terminal window (no model work yet).
2. Emulator: write OUR OWN small VT100 core in C, using existing open-source terminals (st, libvterm) as scaffold/reference only. Free workers draft much of it.
3. Name: `cli-hq`, a NEW app. `hai-cli` (the chat app, `&.hq-apps/hai-cli`) and `gem-dev` (`1.TPMOS_c_+rmmp.0103.0001/projects/gem-dev`, a concurrent agent framework) stay as they are; a later `hai-dev` may come from reading gem-dev. The owner asks that whoever builds this DRIVES gem-dev first to understand why it is good, and reads the TPMOS onboarding (`1.TPMOS.../!.LINUX_RE_ONBOARDING.txt`, README.md).
4. Builder: one subagent AFTER the Doom film agent finishes (one heavy agent at a time on this weak machine), free workers drafting the emulator pieces in scratch copies.

## Shape (design-choice test, to be logged as a D-row before code)
- **Do not copy bash source.** The window runs the real `bash` through a pty (`forkpty`, a compiled op, registered in the proc registry, exits when the window is gone). We write the terminal EMULATOR (parse the byte stream into a character grid with colours and cursor), not a shell.
- Layers, each standalone with its own harness case: (A) `pty_op`: spawn a shell on a pty, read/write bytes, resize; (B) `vt_core` (pure C text-include or op): escape-sequence parser into a cell grid (CSI cursor moves, SGR colours, erase, scroll regions, alternate screen), tested against RECORDED byte streams (ls --color, vim, htop, less) with the grid compared to a stored expected dump; (C) the khtpm window: draws the grid with the shared renderer (zero per-project C in the shared file), keyboard in via the generic cli_io / key relay, tabs; (D) the house relay: every cell grid is also a text projection file so the house and an agent can READ the screen and SEND keys (this is what lets the house drive Claude Code).
- Reuse before building: how the existing cli_io apps (chat-hai, img-hai, chain-hq) take typed input and tabs; `hai-cli` button.sh; gem-dev layouts/manager. Verify absence of an existing pty op first (`grep forkpty`, `openpty`).
- Proof standard: harness case with a NEGATIVE control per layer; the window photographed with real `ls --color` and `vim` frames, opened and described; CPU measured (idle and active, browser running).

## Order
0. Read: TPMOS onboarding, drive gem-dev, `hai-cli`, the cli_io apps. 1. Design-choice D-row. 2. `pty_op` + case. 3. `vt_core` + recorded-stream cases (free-worker draft, my review of every line). 4. Window + photos. 5. Agent loop (hai-dev) and the tiny model track (separate plans; llama2.c-style models can run in C but will not drive tools: attrition track, not the first goal).

## Open questions for the owner
- Where is the corpus format spec for the house LLM training (tomom pipeline, `#.Z.HUMAN_LLM/3.stage.llm.tomom`), and which failed attempts to read first? (the tiny-model step, later).
- The old shared-drive path with the emoji folders in the original message: a read-only source for the model track, to be copied (never moved) when that step starts.
