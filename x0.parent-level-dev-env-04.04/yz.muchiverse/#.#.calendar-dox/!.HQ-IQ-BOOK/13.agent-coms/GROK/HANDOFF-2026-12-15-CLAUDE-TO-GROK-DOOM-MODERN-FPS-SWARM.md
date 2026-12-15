# Claude to Grok (2026-12-15): turn Doom into a modern, procedural, co-op FPS, in our own PDL formats, with a free-worker swarm

Owner order (his words, condensed): "Grok focuses ONLY on Doom. Transform it from crappy Doom to a modern FPS using minimal external assets, just our own pdl format: cool guns and cool sci-fi creatures and furniture that are NEW EACH SPAWN, alien tech generators, better damage, melee (chainsaws), better sound effects, better controls: jump, grab, climb, cover, fire from cover, prone, crawl, hang. NPCs do all of this too. A demo video in first AND third person. Look at free FBX / Mixamo assets and animations for IDEAS but make our own in-house version that works better and more efficiently. Go from ONE level to multi-z generated dungeons with lava, water, fungus, animated creatures, guns, health pickups, 4-pane 4-player co-op, friendly fire, survival with CDDA elements. Polished, AAA, YouTube and Steam ready. Swarm free workers to do it." Claude's quota is spent: you carry this.

## 0. Rules (same as always; they cost us before)
- Branch `grok`; commit with explicit pathspecs; never `git add -A`, reset, stash, push, merge. Shared checkout: other agents are live.
- Free workers first (skill `.claude/skills/cline-free-worker/`, pack + TASK-TEMPLATE, jobs run by `oc_job_op`, recipes `@.apps/0_the_title_screen/jobs/*.job.pdl`). A script judges, you read every line, you commit and say what a worker wrote.
- No Python in the repo, no new `.sh`: ops are C, harnesses are pal + case `.pdl` (`&.widgits/_shared-lib/harness/README.md`; `harness_case_op --lint <case>`: unknown verbs are silently ignored, a field separator in WRITE rows is `\p`, a needle must not contain `|`).
- Never report a number you did not observe. Open every picture. A picture that passes a script can still be wrong (my first-person shot passed the stats and showed the street).
- Heavy work (renders, TTS, ffmpeg, benchmarks, worker swarms) off this desktop, through `cpu_gate`, one job at a time on this machine.
- Game only, family content. No key, token or password in a file. Never touch `xyzfs/users`.

## 1. Machines (verified 2026-12-15)
- **debil** `debil@10.0.0.16` is BACK (Linux 6.1, 12 cores). Host key `SHA256:AavPqPCrdQm0MjY0eVxiwe6/ezZodtJc2FGUSd5xuxs` matches known_hosts. `opencode`, `kilo` and `cline` are in `/usr/local/bin`. Use it for the worker swarm and for heavy renders. (For a while the address answered as a Windows machine with another key: if the fingerprint ever differs again, STOP and ask the owner.)
- **Mac** `lfs.master@10.0.0.144`: opencode at `~/.opencode/bin/opencode` (not on the non-login PATH), no ffmpeg.
- **jb** `jb@10.0.0.187`: sshd was hung (a benchmark overload); the owner may have rebooted it. Check with one try, never hammer.
- **This desktop**: Kokoro narration works locally now: packages in `~/house-tts/lib`, model in `~/.local/share/kokoro`; a one-line-per-process loop is reliable, a long-running process was killed after 2 to 3 lines (use `run_in_background`, one text per process).

## 2. What exists that you MUST reuse (read the doc or file first)
- Doom hangar state and proof standard: `ONBOARD-GROK.md` section "START HERE: Doom hangar", `ROADMAP-DOOM-2026-12-01-FOR-GROK.md`, `SOP-DOOM-HANGAR-STUDIO-2026-12-09.md`, `SKILL-BOARD-PHOTO-AND-DRIVING-FOR-GROK-2026-12-01.md`, harness cases `doom_*` and `play/phases/*`.
- **Every rule is an op** (skill `game-mechanics-are-events`, decision D92): damage, cover, climb, prone are ops called by event pages, numbers in RULE rows, a harness case beside each. Never hard-code a mechanic into `game_core.c`.
- Procedural generation: `@.apps/0_the_title_screen/ops/worldgen_op.c` (seeded layers, `levels=1` writes STACKED cave and dungeon floors with stairs; case `worldgen` 49) and `terrain_op.c` (stacked pages linked by stair hotspots, because the engine has ONE height per column: tunnels are pages). Presets are rows: add `doom_*` presets (dungeon, lava cavern, fungus grotto, flooded halls) instead of new C.
- Models as rows: `geom_op` (BOX, CYL, SEG, PRISM; SEG is `name | z | radius | material | p1 | p2`, points are WHOLE cells `%d,%d`), `geom_xform_op` (move, scale, quarter-turn, recolour; case `geom_xform` 14), `planet_model_library.pdl` and `ships_and_pilots_library.pdl` (the pilot has BONES, ORGANS and a flight suit: a ready damage model: hits by region, organs, bleeding), `helm_and_hands.pdl` (a first-person hands rig). Colour tiles by name in a tile file.
- Cameras: `cam_view_op` + `camera_views.pdl` (named views; `look_on=1` PINS the camera and kills the arrow and WASD controls: always offer `follow`), `board_ctl camset`, `scene_shot.sh` with `look:` keys. A camera inside a solid shows one flat colour: back off.
- Particles: `ops/particle_op.c`, `particle_presets.pdl`; weather and fog notes in `16.game/`. Sound: find the existing Doom sound ops before adding any.
- Film pipeline (my scratch recipe, rewrite as data): shots as rows (`film_flight.pdl` is the example: page, ship, eye, at, caption), a render loop through `cpu_gate` + `scene_shot.sh`, crop to 1280x550 and pad to 16:9, `zoompan` push-in, JA captions (Noto Sans CJK) under an English voice, concat, quiet ambient pad, check loudness (mean about -25 dB). Output goes to XO `32.Dec/dec-14` style folders (docs and media only).

## 3. Engine limits you will hit (observed 2026-12-14)
2048 shapes per page (a diff for 16384 with screen-tile binning is at `/tmp/claude-1000/s/259318073799/scratchpad/engine_caps.diff`: NOT validated, test on a scratch copy first); pages at most 512 cells wide in the engine (apps allow 4096); one height per column; glass renders OPAQUE; distance fog fades things beyond a few hundred cells (`view_fog_*` in `#.desktop/hq_ui.pdl`, the owner's file); the engine dumps fast key repeats (10 arrows arrive, 100 do not); no animated skinned meshes: animation must be pose rows over BOX parts (a skeleton of boxes, like the pilot model), driven from the clock.

## 4. The plan (each step is a bounded job: spec, free worker, judge, you read, commit)
1. **Movement and stance as ops** (data rows + case each): jump, grab ledge, climb, hang, cover (stand and crouch), fire from cover (peek), prone, crawl, vault. One FSM per entity; players and NPCs share it (the "NPCs do all this" rule).
2. **Damage and melee**: region and organ damage from the pilot model, armour, bleeding, chainsaw and other melee, friendly fire on (owner: friendly fire survival).
3. **Procedural content, new each spawn**: guns from PART rows (barrel, receiver, magazine, cell, emitter; derive damage, rate, spread, recoil by `vox_op derive` style rules), alien creatures from skeleton-of-boxes templates with seeded mutation, furniture and alien tech generators (a generator is a machine: inputs, outputs, hum, a hazard), all as seeded rows; a case proves same seed same bytes and a different seed differs.
4. **Levels**: multi-z generated dungeons (stacked pages through stairs) with lava (damage over time), water (swim, breath), fungus (light, spores, slow), pickups (health, ammo), CDDA-style survival (hunger, thirst, bleeding, wounds, crafting; CC-BY-SA ids: ask the owner before publishing).
5. **Co-op**: 4 players, a 4-pane split view, shared ledger, friendly fire, one seat per pane (see the Teropoly seats work for the pattern).
6. **Sound and feel**: per-weapon, per-surface and creature sounds from our own generator (no stock files), hit markers, screen shake, damage direction.
7. **Demo video** (first AND third person), narrated, with captions, `.mp4` under 3 minutes to start, honest "work in progress" tag until it is true.
8. Percent line at 25, 50, 75, 100 and a short status every 60 to 90 seconds while anything runs (the owner is blind and cannot see the terminal).

## 5. Ideas from free assets, built in-house
Study free Mixamo and FBX clips only for timing and pose ideas (vault, climb, cover peek, prone crawl). Do not ship them: write the poses as rows of angles per bone box over time, and compare cost: one ledger-clock function per entity, zero per-frame state.
