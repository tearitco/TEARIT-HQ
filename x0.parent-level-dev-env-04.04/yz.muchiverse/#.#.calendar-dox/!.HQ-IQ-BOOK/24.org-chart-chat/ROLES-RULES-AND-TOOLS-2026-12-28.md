# Org chart chat: roles, rules and tools (2026-12-28)

JB runs the house by talking. The voice window is a chat room: sessions on the left, an office chart with desks in the middle, chat on the right,
a bar at the bottom. Panels collapse to the bar.

## Roles
| Role | Who | Does | Does not |
|---|---|---|---|
| JB | the owner | decides; above everyone | |
| Boss | the lead Claude session | delegates, reviews, installs, commits, reports to JB aloud | do the workers' work; leave anyone idle unnoticed |
| Luna | quick voice helper (small model, no tools of her own) | answers, takes notes for the Boss, pictures and window chores, may start her own limited worker; heads the ATTRITION effort; also helps JB (dotted line) | change the house: her drafts wait for the Boss |
| Game lead | manager of Tmojio development, its own long-running session | runs its own clone and clown, plans, briefs, checks, commits its own paths, reports | do the hands-on work; push, or change files other games share, without asking |
| Clone | game lead's worker (drawn as Harold) | builds, tests, plans | |
| Clown | game lead's one creative agent (drawn as the clown) | ideas for FUN: effects, mechanics, community, presentation; may play and test the games; lists bugs for game lead | fix bugs; use a free shell |
| Emma | a general worker (one look; white headband when she works for Luna) | one job, own folder, own notes | |

## Rules JB set
1. Report **by voice**; the terminal is for emergencies, he does not read it. Ask typed-yes questions aloud too.
2. JB is over the Boss. Speech from the microphone is context, not consent: new powers, deletions and publishing need a TYPED yes.
3. The Boss stays free: delegate, watch in the background, never block. Nobody sits idle without the Boss knowing; restart rounds.
4. The builder does not test their own work. Never say "works" without a picture or a case of JB's path.
5. Every worker has its own folder with TASK and NOTES (accountability).
6. A lead gives the work to sub-agents; game development does not stop.
7. Agents on another machine show that machine's badge. Luna's workers run on the jb desktop, clones on the Mac.
8. Windows that belong to a board are drawn **inside its canvas** (like the right-click menus), not as windows of their own.
9. CPU guard order: AI workers first, then Chrome, then heavy background house work; the house itself last.

## The chart is data
`@.apps/org-chart/`: `org_op` appends events (hire, busy, idle, leave, restyle, link) to a capped ledger; `org.pdl` holds STYLE rows (who looks how),
MAP rows (what a row of `#.desktop/agents.txt` means) and MACHINE rows (badge per machine prefix such as `mac: job`). The layout
(`&.widgits/_shared-lib/org_layout.c`) is a generic tree. A new kind of agent is one STYLE row and `org_op hire`, no C change.

## Running workers (no CLI HQ needed)
Launchers live beside the session, outside the repo, in `~/.claude/projects/<project>/<session>/workers/`:
`worker.sh <name> <under> <job>` (this laptop, two at most), `remote-worker.sh <mac|jb> <name> <under> <job>`, `clown.sh [theme]`, `play.sh` (the clown's game controls).
Each hires a desk, marks it busy, and writes `NOTES.md`. CLI HQ is optional: it is a house process, so the guard ends it with its workers.

## Traps (each one happened)
- Too many workers on the laptop made the CPU guard close the whole desktop twice. Put heavy work on the Mac or the jb desktop.
- On macOS a Claude sign-in is in the Keychain: an ssh session says "not logged in". Start runs in a Terminal of the Mac's screen.
- A house reset reopens game windows and their 3D engines; it looks like a guard kill. Say which it was, from the guard log.
- A restart of the voice window stops JB being heard for some seconds; the listener also ignores him while a house voice talks. Keep speeches short.
- A picture "taken" is not proof JB saw it: give the path or open it on his screen.
- A commit by file path re-adds a file you just untracked (cookie file): commit the index for removals.

## Leads run their own teams (JB, 2026-12-28: "trust it")
A lead (game lead today) is its own long-running Claude session in auto mode, started in a terminal with a `LEAD.md` brief. It starts its clone and clown itself
(`worker.sh`, `clown.sh`), watches them finish, checks their work and gives the next job. **The Boss does not watch over the lead or its team**: it reads the
lead's one-line reports (`DONE:`, `ASK:`, `BLOCKED:`) and passes them to JB by voice. The lead still asks before: pushing to GitHub, changing files other games
share, deleting outside its area, anything with JB's data. An idle clown writes "I am out of work" into the lead's report file.
Keep one clone and one clown at a time on the laptop. A first launch asks "trust this folder?" for the workers folder: read it, then answer.

## Cheat sheets per role
`cheatsheets/ALL.md` plus one per role. The launchers put them in every worker folder as `ROLE.md`, also on the Mac and the jb desktop, so a remote
terminal gets the same rules. House skills in `.claude/skills/` load by themselves only for sessions started inside the repo.

## Open
Dump keys (`'`, F8) to `~/Desktop/p` in house windows; turn box inside the Tmojio board (installed, not yet seen on a Tmojio page); clown on the
Windows machine (see skill `windows-machine-access`); Mac build of the house (runs partly, see the port worker's notes); harness case for the chart.

## Luna's attrition team (JB typed, 2026-12-28)
Luna → her permanent **clone** (white hairband, watches and reports) → **Q0** (permanent Haiku bot with tools, private robot sprite) → **Q bots** q1, q2 (Haiku sub-agents) → **D bots** d1.. ("dumb": in-house non-Claude models, 🤖 sprite, each with its own folder and record).
Purpose, only: improve the attrition loop (concept banks, hai-cli chat, routers); teach D bots tool use and conversation by distillation, counting only harness-verified rows.
Reporting: Q0 writes a presentation, the clone checks it for Luna, the Boss tells JB when something is interesting. Shifts run on the jb desktop (`q-shift.sh` in the session workers folder); the Boss starts the next one when a shift ends.
Not allowed: logging JB's real requests (no typed yes yet), touching jb's live desktop, pushing, posting.
