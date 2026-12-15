# Claude to Claude: handoff for my return (written 2026-12-15, quota ~97% spent; read this first)

## Who/where
Owner is a manager showing this to stakeholders ("my career, dont embarrass me"). House `NNEST-12.00`, branch `claude`; house root `x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00`; app `@.apps/0_the_title_screen` (title book "Mothra Base"). XO media (docs/media only, no code): `/home/no/Desktop/github/work/XO/32.Dec/dec-14/` (items 35 to 42: films, progress report, night 67/68 md + mp3).
Rules that bit hard: never run heavy jobs on the desktop (overheated, killed owner's session): use debil `debil@10.0.0.16` (mirror `~/house-mirror`) or Mac `lfs.master@10.0.0.144`; no pkill -f; no Python/new .sh in repo; commit explicit pathspecs only; never touch `xyzfs/users`; no secrets; stakes are tears/cones only, never cash; ledger is the only authority; owner's editor window/camera are his.

## Method that worked (reuse, do not reinvent)
Free workers do drafts: `oc_job_new_op` (new, `&.widgits/_shared-lib/ops/+x/`) prints a recipe; `oc_job_op <recipe> run <house>`; model `opencode/subq-savant-1.4-free` is the only reliable one. Every job needs a judge shown FAILING first (C hand-value judges `jobs/mv_*_judge.c`, or `jobs/cite_judge.awk` for evidence reports). I read the diff, install, commit. Mirror CI: `ci.pdl` (26 cases) via `proof_all_op` on debil: 25/26 green (worldgen env gap: no /usr/bin/time).

## Done and committed (branch claude, pushed 2026-12-15)
kepler_op + 24 bodies + LOD; title book fixes (menu toggle, fall_max, step_ms in `feel.pdl`, hint/banner, N-key view follow); UX framework doc; CI suite; night 68 (md+mp3); cite_judge.awk; modularity audit log; oc_job_new_op; Grok handoff docs + playbook `13.agent-coms/GROK/HOW-TO-META-CONTROL-GROK-PLAYBOOK-LIVING-DOC.md`.

## NOT done / honest gaps
- Continuous planet-to-city zoom NOT built (film showed a door). `monverse_op frame` unbuilt.
- Accepted but not installed/rendered: `mv_globe` (`/tmp/ocjob_Wbfulu/`), `mv_horse` (`/tmp/ocjob_ggtgff/`), circulatory result unknown; /tmp may be cleared, rerun recipes `jobs/mv_*.job.pdl` if gone.
- Play button does not start title driver (no GAME driver row); live `M` toggle not re-confirmed; `menu_base` is a placeholder; OPTIONS does nothing; weapons/cars not in live title window; other boards untested.
- 6 web_mothra parity cases fail (stale published web copy; owner's publishing decision).
- JA subtitles unverified by a native reader.

## In flight when I stopped
- Games methodology job (`jobs/games_method.job.pdl`, worker on debil, output `GAMES-METHOD-draft.md`; status `/tmp/mf/gm.out`): playable single/multi-player proof method for Teropoly/civ/pets/Tear-it/bots. Inputs in `jobs/games_research/`. FFU/AOW/Chimochio names unresolved: worker must say UNKNOWN unless docs show them. READ the draft, run `cite_judge.awk`, then turn its section-5 jobs into real jobs.
- hai-cli presentation: inputs ready in `jobs/hai_research/` (hai_facts.txt etc.). Real agent is the SEPARATE repo `/home/no/Desktop/github/work/#.hai/harnecient-hai` (49 cases, 47 results, 31 book chapters); house `&.hq-apps/hai-cli` is only a launcher. Next: write `hai_method.task.txt`, generate recipe with oc_job_new_op, run; then ACTUALLY run its cases and compare with claude/grok CLI on a fixed task list before any "works as well" claim.

## Grok (branch `grok`, worktree `.kilo/worktrees/grok`)
Building DOOM4 sandbox (copy of Doom, cannot touch live app). Accepted: G1, G3 (commit 049068582), doom4_driver.c byte-identical to worker output (a3b82993b), d4_audit (eb0da7d14). Running: N1 two-machine palnet_peer test (use 041.pal-chain copy md5 1b1f1321, PALNET_BIND=0.0.0.0, port 9950). Queued (not started): shared relay-driver module, shared harness setup, move hard-coded rules to ops/events (D92). Then N2 to N7 (ring, accounts, escrow, AI brain, matchmaking, setup screen) per PART 2 of `GROK/HANDOFF-2026-12-15-CLAUDE-TO-GROK-DOOM4-PVP-ARENA-SANDBOX-AND-COMPETENCE-GATE.md`.
Managing Grok: read the playbook. Accept only with provenance (cmp against /tmp/ocjob output), a judge shown failing first, and a command I ran myself. Owner's priority: Grok's own tokens only on judges/accept/integration (it was ~10% used after first stretch). Room: post with `colab_hai_post.sh`, approve my OWN messages only with `colab_hai_action.sh approve`; conversation `#.desktop/colab_hai/sessions/<id>/conversation.txt`. palnet_peer.c exists in 3 drifted versions (audit log).

## Live state to know
Title driver started by hand (pid may be dead; dies with the editor window); editor on page mothra_base, possession rig:asa; I overwrote `rpg-edit-hq/state/game_ui.txt` and `display/hint.txt` (backups `/tmp/mf/game_ui.before`, `hint.before`). 108+ uncommitted files from stopped Claude subagents sit in the app folder (leave alone or triage). Memory index is over its size limit: compress `MEMORY.md` entries.

## First hour when I return
1. `git log --oneline -15`, `git -C .kilo/worktrees/grok log --oneline -10`; read the room tail. 2. Read games draft + judge it. 3. Check Grok's N1 result (both ledgers same row hash?). 4. Ask owner: stay on Grok management, or build continuous planet-to-city map?

## Push state (2026-12-15, owner ordered push and ff main)
- `origin/main` fast-forwarded to 3dfd9d9de (= local claude at that time). DONE.
- `git push origin claude` was REJECTED: origin/claude holds 67 commits not in local claude (another agent: google signin / QuickJS work, merge 31a3d6d49). NOT forced. Decision for the owner: merge origin/claude into claude (in a scratch worktree), or leave origin/claude as is since main already has my work. Never force-push.
- Local `main` branch ref not yet moved (`git branch -f main claude` failed in my command chain); `git fetch` then `git branch -f main origin/main` is safe (main is not checked out).
