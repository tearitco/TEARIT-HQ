# 🌟 voice-hai & hai-cli — how they work (for an external AI)

> 🧠 A plain-language explainer of two house windows — **voice-hai** (the voice-light window + its always-on ear) and **hai-cli** (the "hai" FSM chat window) — written so another AI assistant can explain them back accurately. Grounded in the TEAR-IT CO HAI white paper and the house sources copied for this job.
>
> 🏷️ **Honesty legend** (the house's own rule — the paper is explicit about it): 🟢 **BUILT** = present and supported by the sources; 🟡 **PROPOSED / NEXT STEP** = a direction, not a claim; 🔮 **LONG-TERM VISION** = needs design + evidence; ⚠️ **EXPERIMENTAL** = works but is sketchy/risky. A blueprint is a map, not a claim that every room is built.

---

## 🗺️ How to use this doc

- 🎯 **If you are an AI assistant:** read Parts 1 and 2 to answer "what is voice-hai / hai-cli and how do they open?", and Part 3 for "what could hai-cli learn and how would we know it worked". Every claim is traceable to a source file listed in 📚 Sources.
- 🧱 **The one rule to remember:** 🎮 *the game/ledger is the authority on what happened.* A window or an AI saying "I did it" is not proof that a move occurred. (White paper §1, §6.)
- 🧩 **Naming note:** in the paper, **HAI** = the wider Harnecient AI programme; a small state-machine/chat component is also called `hai`. This doc uses "hai-cli" for the chat window and "the learned player" for the policy that actually chooses moves — they are **not** the same thing. (White paper §2.2.)

---

## 🎙️ Part 1 — voice-hai (the voice-light window + its ear)

### 🏠 What it is
🟢 **BUILT.** voice-hai is a window labeled **`hai-voice`** (the app file `voice-light.xhtpm`, book `voice-hai`, page `tearit-castle`). It is the house chat room with a microphone: while it is open, the house listens to you and writes down what it hears as text, locally. Opening it turns the microphone **on**; closing it turns the microphone **off**. (It stays listening while minimized — see the ear below.)

🔌 **How it opens from the top bar:** the top bar has an **`h-ai`** cell (strip-cell-15). Its menu contains a row **`hai-voice`** (menu id `ai_menu_13`) that opens this window. (The sibling row `hai-cli`, `ai_menu_12`, opens Part 2's window.) The `h-ai` cell is the 15th cell of the top bar; the menu rows are data in the taskbar definition (`livedesk_taskbar.pdl`) and are dispatched by the taskbar manager.

### 👂 The ear (voice_ear) — how the listening works
🟢 **BUILT.** The ear is a small program, `voice_ear`, and the window's `<module>` runs `voice_ear run`, so **the microphone is on exactly while the window is on screen** (and while it is minimized). Key behaviour, from the source header:

- 🎧 It reads the microphone in **100 ms chunks**. Speech that is louder than the room by **9 dB for 2 chunks** lights a level bar that follows the volume.
- ✂️ After **700 ms of quiet** or **14 s**, the piece is cleaned (high-pass, gain), **transcribed here on the machine by `hear` (whisper)**, and its **audio is deleted**. Only text is kept.
- 📝 It appends **one row per piece** to `heard.txt`, newest last, **at most 200 rows**. The row format is exactly:
  `<epoch>|<who>|<text>`
  - `<epoch>` = the time;
  - `<who>` = the name (from `wake.pdl`) that was spoken, or `reply` if the piece started within **12 s after a house voice**, or `-` for anything else;
  - `<text>` = what was heard.
- 🤐 **Nothing is sent anywhere.** It is local only. An agent that watches the file acts on named rows only. While a house voice plays (`playing.txt`, written by `voice_say`) the ear **closes**, so it never hears itself.
- 🔁 **One ear at a time.** A lock file (`ear.txt`, holding the pid) prevents a second ear; a second start exits with code **4** (0 = ended, 1 = failed, 2 = usage, 4 = already running). The microphone level is lowered while it runs and put back at the end. `--file` streams a file instead (tests, no microphone).

### 🧩 The window itself
🟢 **BUILT.** The window is laid out like the RPG editor: a top bar (book / page / menu / player / db / clock), a light and a typing line at the bottom, and **three panels, each its own and never merged**:
- 📋 **SESSIONS** (left) — click one to show it;
- 🏢 **ORG** (middle) — the office picture;
- 💬 **CHAT** (right) — the conversation.

Each panel collapses with its own `_` button or a bottom-bar button (which brings it back); the window shrinks to what is open. The bottom bar has those buttons plus one button per agent. There is an **`In: ON/OFF`** tab (keys drive the scene when on, the typing line when off), a time tab, and typed commands such as **`/help`** and panel toggles (sessions / org / chat) and player play/stop. State lives in `state/ui.txt`, `state/chat.txt`, `state/panels.txt` (and ctx/terra), all written by `voice_ear.c`; the office picture is kept outside the house (private art). Keys include `?`, `\`, `y u i o p`, `q w e s a d`, and the shifted variants.

✅ **Status:** 🟢 BUILT. (The window was closed during an earlier crash; reopening it from the `h-ai` menu is the fix in progress — the `hai-voice` menu row now launches it.)

---

## 💬 Part 2 — hai-cli (the "hai" FSM chat window)

### 🏠 What it is
🟢 **BUILT as a window.** hai-cli is the **"hai FSM chat window"** (W0: it **follows the chat ledger**). It is a **chat / helper** window: it can explain ledger information and propose commands. ⚠️ **It is NOT the learned game policy.** The thing that actually chooses game moves is a separate learned player (e.g. the DSR `hai` player described in the learning proof). Keep the two apart: hai-cli talks and proposes; the harness + the learned player act and are verified against the ledger. (White paper §2.2; `HARNESS-RULES-AND-IRL.md`.)

### 📦 Where it lives (a separate repo, not copied into the house)
🟢 **BUILT.** The hai-cli **launcher** is `&.hq-apps/hai-cli/button.sh`. It is only the launcher — the window, ops and data are in the **separate `harnecient-hai` git repo** (`github.com/jbro885wgu/harnecient-hai`, branch `hai`), whose path is in `hai_home.pdl` as `HAI_HOME` (here: `/home/no/Desktop/github/work/#.hai/harnecient-hai`). The window is `window/hai.xhtpm`; the programs are `hai_manager`, `hai_send`, `hai_session`, built from `window/*.c` with `ops/hai_chat_core.c`. There is also a restorable **snapshot** of the whole `#.hai` folder (867 files, 4.7 MB, full git history) in `backup/`. `HAI_HOME` can be overridden by an environment variable; if that path cannot be created it falls back to `~/.local/share/harnecient-hai`.

### 🚀 How it opens from the top bar
🟢 **BUILT.** The **`h-ai`** cell menu has a row **`hai-cli`** (`ai_menu_12`) that opens it via the launcher (the launcher registry `livedesk_launchers.pdl` maps `launcher_hai_cli` → `&.hq-apps/hai-cli/button.sh`). The manager runs the launcher; the launcher starts the window as its own detached X11 window.

### ⬇️ Auto-install on click — ⚠️ EXPERIMENTAL
⚠️ **EXPERIMENTAL / SKETCHY.** If the package folder is missing, a taskbar click can **clone the repo from the internet and compile the missing programs** (`button.sh run/ensure`): clone `harnecient-hai` (branch `hai`) into `HAI_HOME`, then build any missing of `hai_manager`/`hai_send`/`hai_session` through the cpu gate. Constraints: nothing outside the package folder, no sudo, **one network use (the clone)**. It can be **turned off** with `HAI_AUTO_INSTALL | off` in `hai_home.pdl` (then a missing package only prints how to get it). The owner has called this experimental. 🔴 **Do not treat auto-install-on-click as a stable production default.**

### 💾 Backup / restore
🟢 **BUILT (as a snapshot).** `backup/hai-snapshot-2026-11-29.zip` is the house's own copy of the whole `#.hai` folder (full git history, branch `hai`, last commit `b364e73`), with the compiled programs and `*.log` left out (they are rebuilt). Restore: unzip it to make `./#.hai`, then `sh button.sh ensure` to rebuild the three window programs. ⚠️ The zip is a **snapshot, not a sync** — refresh it after real work, and keep the old one until the new one restores. (Tested: 867 files back, `git log` works, `HAI-IQ-BOOK` byte-identical.)

### ⚙️ What it can do / what it is not
- ✅ Can: chat, follow the chat ledger, explain ledger info, propose commands (as a helper).
- ❌ Is not: the learned game policy, a neural network, or a place where game rules live. (White paper §2.2; PAL should order steps but not hold game logic.)

✅ **Status:** 🟢 the window/launcher are built; ⚠️ auto-install-on-click is experimental.

---

## 🧠 Part 3 — strategies for hai-cli (using the HAI architecture)

### 🎯 The goal: let hai-cli learn from you
🟡 **PROPOSED.** The white paper and the desk's own notes agree on the shape: the current learner is small, transparent and works by **hill climbing** (change one weight, keep it if the score improves). The missing piece for learning from a **person** is a **recorder for a person's moves**; the learner itself is built. (Source: `HARNESS-RULES-AND-IRL.md`, "hai-cli: feasibility of learning from you"; `LEARNING-PROOF.md`.)

### 📊 What has actually been measured (Desk Street Raider, 40 unseen games)
🟢 **BUILT / MEASURED.** Median growth per year, on 40 games the player never saw:

| player | learned from | median growth/yr | went broke |
|---|---|---:|---:|
| untrained | hand-written weights | 26.3% | 0/40 |
| teacher (`hai`) | 60-try hill climbing, best of six | **32.9%** | 0/40 |
| copy, one game | IRL, 216 decisions | 32.0% | — |
| copy, six games | IRL, 1,296 decisions | 32.9% | — |
| bargain (plain buy-cheap robot) | — | 20.6% | 0/40 |

📌 **Read with care** (the sources insist): the teacher is a *machine* scoring the same facts (an easier imitation task than a human); "held-back" meant every fifth decision of the demo games, not separate games; it is **one decision at a time** (no long-horizon reasoning); about **one choice in five differed** (ties not separately measured); and **scaling the facts mattered** (without divide-by-largest-size the first fit matched ~47% and played worse). Against the teacher on the same games, the six-game copy was higher in 21 and lower in 19.

### 🧱 The four things learning needs (start dumb)
🟢 **BUILT / PRINCIPLE.** Per `LEARNING-PROOF.md`, learning needs exactly four things, and **none of them asks for a clever method**:
1. 🧠 behaviour that can change;
2. 🎯 a score that cannot be talked into anything;
3. ↩️ a way to keep or undo a change;
4. 🧪 a test on data the learner never saw.
**Start dumb. Make the clever thing beat the dumb one on unseen games before anyone believes it.** No neural net, no GPU, no training data, no theory required. (This is exactly what dumb hill climbing demonstrated: 32.9% vs 26.3%, 0/40 broke.)

### 🔁 The strategy, concretely
1. 🏁 **Use the proven learner as hai-cli's policy.** The DSR hill-climbing player (32.9% vs 26.3% untrained) is the baseline; any hai-cli policy must beat it on held-out games before it is believed.
2. 🎤 **Add the missing piece: a person-move recorder.** Record, for each decision, the legal moves that were on offer with their facts, and the move a person chose. That is the demonstration data the learner needs. (This is the explicit "missing piece".)
3 🧑‍🏫 **Learn from the demonstration** with the built learner — IRL (averaged structured perceptron, as in `irl_op.c`) for a starting policy from a person's choices, or continued hill climbing. Scale facts (divide by largest size). Keep learn / choose / test sets separate.
4. 🥧 **PAL as the outer loop — not the logic.** PAL should order the steps (record → learn → test). It must not hold game rules. Keep the layers apart: **pal orders the steps; `.pdl` rows describe the states, limits and button chains; C ops do the work.** Make each op short, one game per `exec`, and have **each op write a `DONE|...` row — a missing row means failure** (the pal cannot ask "did it work?" from `exec` alone, which discards output and exit status).
5. 🧪 **Prove it with the evaluation kit**, never a good demo: untrained baseline + random-legal baseline + current best + new candidate; fixed recorded seeds; separate train / selection / test games; median **plus spread**, not the best run; choice agreement when imitating a teacher; and report rule violations, refused moves and failed actions alongside the score. (White paper §10.)
6. 🔮 **Only then consider more complexity** — a small hidden layer / value estimate, and eventually the white paper's **proposed 3D matrix (216 × Actions × Time)** with attention over words / concepts / tool calls. That matrix is 🔮 **a concept sketch, not built**; add it only if it beats the simple scorer on the same seeds and test sets. (White paper §8, §12.)

### 🧪 How we'd know it worked (minimum bar)
🟡 **PROPOSED.** A believable hai-cli learning result needs: the four things above, a **person-move recorder**, a **harness that uses the same buttons a person presses** and **verifies the ledger after every move**, fixed seeds, separate sets, and a **held-out** win. If the fancy version does not reliably beat the dumb one on unseen games, keep the dumb one. (White paper §6 rules, §9–§10.)

---

## 🛡️ Status ledger (honest summary)

| thing | status |
|---|---|
| voice-light window + `voice_ear` (mic while open, heard.txt, local only) | 🟢 BUILT |
| `hai-voice` reachable from the `h-ai` top-bar menu | 🟢 BUILT (row `ai_menu_13`) |
| hai-cli chat window + launcher (separate harnecient-hai repo) | 🟢 BUILT |
| hai-cli auto-install-on-click (clone + compile) | ⚠️ EXPERIMENTAL |
| hai-cli backup snapshot + restore | 🟢 BUILT (snapshot, not sync) |
| hai-cli as a learned policy / with a neural net | 🔮 / ❌ NOT the case — it is a chat helper; the learned player is separate |
| person-move recorder for hai-cli | 🟡 NOT BUILT (the missing piece) |
| IRL / hill-climbing learner | 🟢 BUILT and measured (in DSR) |
| proposed 216×Actions×Time attention matrix | 🔮 CONCEPT, not built |

---

## 🙋 Advice requested (to the reading agent)

If you are the agent reading this, please tell us:
1. ✅ **Accuracy:** is anything above wrong, stale, or missing relative to the live house? (The code and a fresh run win over any doc.)
2. 🧩 **Gaps:** what would an external AI need that this doc does not give (exact commands, file paths, how the harness verifies a move, how the recorder should log)?
3. 🎯 **Strategy critique:** is the Part 3 plan (person-move recorder → IRL/hill-climb → PAL outer loop → only then complexity) the right order, or would you sequence it differently? What would you test first?
4. 🧪 **What to try:** a concrete first experiment (e.g. record a person's moves in DSR, fit, and test on unseen games) and what result would make us continue vs stop.
Reply with corrections and a first experiment; we will fold your advice in and re-check against the code.

---

## 📚 Sources (copied for this job)
- `whitepaper.md` — TEAR-IT CO, *Harnecient AI — A practical architecture…* v0.1 (2026-12-31).
- `hai-cli_button.sh`, `hai-cli_hai_home.pdl`, `hai-cli_backup_README.md` — the hai-cli launcher, its package path, and the backup/restore snapshot.
- `dsr-hai_HARNESS-RULES-AND-IRL.md` and `dsr-hai_LEARNING-PROOF.md` — harness rules, IRL results, the dumb-learning proof, and "what hai-cli can do with it".
- `livedesk_taskbar.pdl`, `livedesk_launchers.pdl` — the `h-ai` menu rows (`hai-cli` `ai_menu_12`, `hai-voice` `ai_menu_13`) and the launcher registry.
- `voice-light_xhtpm.txt`, `voice_ear.c` — the voice-light window and the ear implementation (headers and behaviour).

*🔴 The TEAR-IT CO promise: build the small thing, prove it works, keep the receipts, then teach it to do something bigger. A world becomes more alive one verified decision at a time.*
