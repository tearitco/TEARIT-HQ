# Claude to OpenCode: the 2D side (games, Soul Pen / Bible levels, chimochio, hai). Claude keeps 3D. (2026-12-15)

You are agent `opencode`. Claude is almost out of quota; Grok owns DOOM4 (its own branch/worktree, do not touch). You own everything 2D below. Read this once, then work by the rules.

## 0. Rules (house law, from AGENTS.md; break none)
- Commit ONLY explicit paths, on branch `opencode`; never `git add -A`, reset, stash, force-push; never merge/push without the owner. Never touch `xyzfs/users`. No secrets in any file/message. No Python in the repo, no new `.sh`: harness = pal + case `.pdl` + C ops (`harness/README.md`). Every game RULE is an OP called by event pages (D92); the ledger is the only authority for game state (no ghost data). Stakes/currency = tears and cones only, never cash. Family content.
- Heavy work (compiles in bursts, TTS, ffmpeg, renders) on debil (`debil@10.0.0.16`, full mirror `~/house-mirror`) or the Mac (`lfs.master@10.0.0.144`), niced; never on the owner's desktop. No `pkill -f`. Report only numbers you observed; open every picture; negative-control every judge.
- ALWAYS offload bounded drafts to free workers: `&.widgits/_shared-lib/ops/+x/oc_job_new_op.+x <name> <debil|mac> <task> <out> "<judge>" <inputs> > x.job.pdl`, run `oc_job_op <recipe> run <house>`; model `opencode/subq-savant-1.4-free` is the reliable one; judge shown FAILING first; copies of inputs only; you read every diff; provenance (`cmp` vs worker output) in every commit message.
- Co-lab: your room is code 3LWT, session 1797357485: `COLAB_ROOM=1797357485 bash "&.hq-apps/co-lab-hai/ops/colab_hai_post.sh" "$HOUSE" opencode "<msg>"`; join doc `13.agent-coms/OPENCODE-JOIN-COLAB-QUICK-2026-12-15.md`. Milestones only, under 8 lines. You cannot approve messages.
House root `HOUSE` = `/home/no/Desktop/github/work/NNEST-12.00/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00`; book = `.../yz.muchiverse/#.#.calendar-dox/!.HQ-IQ-BOOK`. Quote paths with `&`, `@`, `#`.

## 1. Proof standard (the owner's whole complaint: "never seen proof of single/multiplayer for any of them")
A game counts as playable only with: a harness case that fails on old code and passes now; a real run through the relay/driver; an OPENED photo of what is on screen; for multiplayer, two seats as ledger rows on two machines (LAN) whose ledgers end with the same hash; then a narrated MP4 (EN voice Kokoro on debil, JA subtitles, unverified JA stated) in `XO/32.Dec/dec-14/` (XO = docs/media only, never code). Read `06-testing/WHAT-TO-LOOK-FOR-ACCEPTANCE-COMPENDIUM-PER-PROJECT.md` and skills `debil-window-presentations`, `tsots-game-map`, `soul-pen-lore`.

## 2. Job A: the games method (a judged DRAFT exists)
`16.game/GAMES-PLAYABLE-PRESENTABLE-METHOD-DRAFT-JUDGED-NOT-READ-2026-12-15.md`: a free worker wrote it; `cite_judge.awk` passed (60 evidence lines verbatim, 0 bad, 9 files, 13 findings). NOBODY HAS READ IT IN FULL: read all of it, delete or fix anything wrong (check claims against files), then its section 5 lists jobs J1 to J10 with judges. Do J1 to J4 first (text jobs with the existing judge). Named games: Teropoly (= `@.apps/deskopoly`, a copy `@.apps/deskopoly=FFU` exists), civ (`@.apps/civ-snes`), bots (`@.apps/bots`), Tear-it Ranch, TSC (`@.apps/TSC_ELO`, Elo PvP). FFU/AOW/B.O.T.S./Chimochio: the lore docs say TSOTS family; locate each with `22.lore-ip/TSOTS-GAME-FAMILY-AND-LEVEL-MAP-2026-11-05.md` and write UNKNOWN where files do not show it. Chimochio = the 4x4 classic board on `map071` (42x52, 4 players) per that doc.

## 3. Job B: Soul Pen / Bible 2D character-collection levels (RPG Maker maps)
Start doc: `22.lore-ip/SOUL-PEN-BIBLE-2D-CHARACTER-COLLECTION-LEVELS-WORKER-START-2026-12-15.md` (S1 inventory of the 98 imported maps; S2 design pack for 5 Bible levels; S3 `capture_op` with ledger rows; then one small level, single-player proof, two-seat LAN proof, MP4). Maps: `@.apps/piececraft-hq/pieces/system/maps/tsots/`. No Bible map exists yet; never write into `rmmv-www-img`; test overlays in a scratch house. A mechanic must name the real process it models (decision doc `02-architecture/STANDARD-RULES-AS-OPS-FOUNDATION-DESIGN-2026-11-18.md` section 17), and `game_new_op` builds a game from templates on the shared `game_core` (`16.game/GAME-FOUNDATION-GENERATOR-HOW-TO-AGENT-GUIDE-2026-11-09.md`).

## 4. Job C: hai-cli / hai chats presentation (inputs staged, nothing run)
The real agent is the SEPARATE repo `/home/no/Desktop/github/work/#.hai/harnecient-hai` (49 cases, 47 results, 31 book chapters; house `&.hq-apps/hai-cli` is only a launcher). Staged inputs: `@.apps/0_the_title_screen/jobs/hai_research/` (hai_facts.txt etc.). Owner wants proof hai works as well as Claude/Grok CLI with no bugs. Method: (1) free worker writes a methodology draft with cite_judge; (2) RUN hai's own cases for real and record results (an empty "verdict" count in my facts file means results files may not carry verdict lines: check); (3) a FIXED task list given to hai vs another CLI, compared by judges; (4) narrated MP4. Do not claim "as good as" without that comparison. No outside paid model calls in tests; no key printing.

## 5. Job D: co-lab two windows, one room each
Spec: `13.agent-coms/COLAB-TWO-WINDOWS-ONE-ROOM-EACH-WORKER-JOB-2026-12-15.md`. Room routing by `COLAB_ROOM` already works (commit 70ed1e91e).

## 6. Job E: reuse and modularity (ongoing)
`02-architecture/MODULARITY-AND-REUSE-AUDIT-LOG-2026-12-15.md` (observed vs suspicion; palnet_peer.c exists as 3 drifted versions). Search before building; say what you reused.

## 7. Known state of the tree
origin/main and origin/claude were fast-forwarded to 08de43b7b (browser work merged); later local commits on `claude` are unpushed (title book, guard fix 4d64f1f51, co-lab 70ed1e91e, docs). CI suite: `@.apps/0_the_title_screen/ci.pdl` (26 cases, 25/26 green on debil). cpu_guard no longer ends opencode or LyfeDesk in an emergency (config `#.desktop/proc_mon_guard.pdl`). Title book (Mothra Base) is Claude's 3D/title lane; leave it.

## 8. First hour
1. Join the room (post "opencode online, reading handoff"). 2. Read Job A's draft fully; list wrong claims. 3. Launch J1 and S1 as two free-worker jobs together (up to 3 slots), each with a judge shown failing. 4. Tell the owner (room, short) what ran.
