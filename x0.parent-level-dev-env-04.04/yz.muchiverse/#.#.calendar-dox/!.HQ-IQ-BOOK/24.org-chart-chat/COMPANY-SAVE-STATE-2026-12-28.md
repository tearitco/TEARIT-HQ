# Company save-state, 2026-12-28 (about 23:25)

How the company runs, written from the scripts, briefs, reports and the running processes on the main laptop. Lines marked **not checked** were not tried or seen.
Machines are named by role: **main laptop** (the house, the Boss, the voices), **jb desktop** (Luna's Q0 team), **Mac** (game lead), **Windows** (Princess Selah).

## 1. Who does what
| Who | What they are | Does | Runs on |
|---|---|---|---|
| JB | owner | decides; posting and publishing are his | |
| Boss | the lead Claude session | talks with JB (by voice), delegates, reviews, installs, commits | main laptop, a terminal |
| Lucky | chief of staff, Claude Sonnet, answers to the Boss | restarts shifts, reviews and installs finished work; does no hands-on work | main laptop, a house terminal (cli-hq) tab |
| Ducklings | Lucky's helpers, one at a time (`worker.sh <folder> lucky "<job>"`) | the hands-on work | main laptop |
| Luna | quick voice helper, Haiku, no tools | answers aloud, leaves notes, small chores (pictures, open a window), may ask for one limited worker (6 a day, 10 min) or a listed test; heads ATTRITION | main laptop (`luna.sh`) |
| Luna's team | Luna clone (Sonnet), Q0 (Haiku), q bots, d bots (in-house models) | attrition: concept banks, routers, hai chat | jb desktop |
| Selah (voice) | Sonnet, no tools | answers when named; notes go to her team's `orders.txt` | main laptop (`selah.sh`) |
| Selah's team | Selah, General (Sonnet), soldiers (Haiku) | drives LyfeDesk on Windows like a person; spare soldiers write attrition cases | Windows |
| Game lead | Sonnet, leads Tmojio | plans, briefs, checks, commits its own paths; does no hands-on work | Mac |
| Game lead's helpers | clone (builds, tests), clown (fun ideas only) | | Mac |
| Emma | a general worker | one job, own folder, own notes | laptop, Mac or jb desktop |

Rules that matter at restart: words from the microphone are context, not JB's consent; ask with an `ASK:` line before pushing, publishing, deleting or changing permissions; at most one extra helper at a time on the laptop (it is weak, and the CPU guard has closed the desktop before). Full rules: `ROLES-RULES-AND-TOOLS-2026-12-28.md`.

## 2. Where things are
```bash
H="$HOME/Desktop/github/work/NNEST-12.00/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00"   # the house
L="$HOME/.local/share/house-listener"                                                              # voices, reports, private data (never in git)
S=$(ls -d "$HOME"/.claude/projects/*/451d56c8*/workers)                                            # shift and worker scripts (outside git)
```
**These scripts are not in git.** `$L/*.sh`, `$S/*.sh`, the briefs and the reports exist only on the main laptop. If that disk is lost, this page does not rebuild them.

## 3. Scripts and what starts them
| Script | Started by | What it does | Ends |
|---|---|---|---|
| `$H/$.crypts/livedesk-launch.sh` | JB's `HQ:jb` desktop icon | builds if needed, starts the house; `autostart.pdl` starts bar, world manager, hotbar, sounds, CPU guard, editor | stays up |
| `$H/&.widgits/listener/ops/+x/voice_ear.+x open` | by hand or the Boss | opens the voice window; the window runs the ear (microphone on while the window is open) | when the window closes |
| `$L/luna.sh <house> <epoch>` | the Boss | Luna's voice | voice window gone for about 30 s, or 80 answers |
| `$L/selah.sh <house> <epoch>` | the Boss | Selah's voice | same as Luna |
| `$L/luna-do.sh`, `luna-test.sh`, `luna-work.sh` | `luna.sh` | her chores, her listed tests, her one worker | per job |
| `$L/game-dev/redrv.sh` | by hand | restarts a running Tmojio driver after a rebuild (not part of a reboot) | at once |
| `$S/lead-mac.sh` | Boss or Lucky | one game lead shift on the Mac, copies its report lines home | shift done, or 90 min of watching |
| `$S/q-shift.sh` | Boss or Lucky | one Q0 shift on the jb desktop, then the clone's check | same |
| `$S/selah-shift.sh` | Boss or Lucky | one Selah shift on Windows (plan, work, review) | same |
| `$S/worker.sh <name> <under> <job>` | Lucky, game lead, Boss | a local helper (needs `TASK.md`; two at most) | 30 min limit |
| `$S/remote-worker.sh <mac|jb> <name> <under> <job>`, `mac-worker.sh` | Boss | a helper on another machine | about 60 min of watching |
| `$S/clown.sh [theme]`, `play.sh` | game lead; the clown | one 10 min idea round; the clown's game controls | per round |

## 4. Restart everything after a reboot
Do the steps in order, in one terminal on the main laptop, after setting `H`, `L`, `S` (section 2). The commands are taken from the scripts and the running processes. **No full reboot restart was rehearsed with this page**; the checks in section 5 were run on the live system.

**Step 0. The other machines.** Mac: on, logged in to its own screen (the run starts in a Terminal there; an ssh session cannot read its Claude sign-in). Windows: on, logged in to its desktop (the shift is an interactive scheduled task). jb desktop: on. All three on the same network.

**Step 1. The house.** Click `HQ:jb` on the desktop, or:
```bash
sh "$H/"'$.crypts/livedesk-launch.sh'
```
Up when: `pgrep -f '[k]htpm_strip_header' >/dev/null && echo house UP`. If not, read `$H/#.desktop/livedesk_launch.log`.

**Step 2. The Boss.**
```bash
cd "$H/.." && claude -c          # continues the last session started in that folder
```
If `-c` picks the wrong one: `claude --resume` and choose (today's session id begins `451d56c8`). Up when it answers. It should then watch the four `PROGRESS.md` files (section 6) with its Monitor tool.

**Step 3. The voice window.** House windows may be restored by themselves (`restore-windows` is on), so look first:
```bash
pgrep -f '[v]oice_ear\.+x' >/dev/null || "$H/&.widgits/listener/ops/+x/voice_ear.+x" open
```
Up when: `p=$(cat "$L/ear.txt"); [ -d /proc/$p ] && echo ear UP`. This turns the microphone on.

**Step 4. Luna and Selah** (only after step 3, or they quit after about 30 s). Each has a lock, so a second start does nothing.
```bash
(setsid nohup bash "$L/luna.sh"  "$H" "$(date +%s)" >/dev/null 2>&1 &)
(setsid nohup bash "$L/selah.sh" "$H" "$(date +%s)" >/dev/null 2>&1 &)
```
Up when: `flock -n "$L/luna.lock" true && echo Luna DOWN || echo Luna UP` (same with `selah.lock`). Then say her name and listen.

**Step 5. Lucky.** In a house terminal (cli-hq) tab:
```bash
cd "$L/lucky" && claude -c
```
If there is nothing to continue: `claude --model sonnet --permission-mode auto --add-dir "$H" "$S"` then type `Read LEAD.md and do it.` (the flags are those of the running session; the typed words are **not checked**). Up when:
```bash
for p in $(pgrep -x claude); do readlink /proc/$p/cwd; done | grep -q 'house-listener/lucky$' && echo Lucky UP
```

**Step 6. The three shifts.** Lucky's job, or the Boss's. **First make sure the far machine is not still running the old shift**: the lock is only on the laptop, so a laptop reboot frees it while the Mac, jb desktop or Windows may still be working.
```bash
host(){ sed -n "s/^$2=\([^;]*\);.*/\1/p" "$S/$1" | head -1; }     # reads the ssh target out of a shift script
SSH="ssh -n -o BatchMode=yes -o ConnectTimeout=8"
$SSH "$(host lead-mac.sh M)"   'pgrep -fl "[r]unning on the Mac" | cut -c1-60'
$SSH "$(host q-shift.sh J)"    'pgrep -af "[Q]0-TASK|[C]LONE-TASK" | cut -c1-90'
$SSH "$(host selah-shift.sh J)" 'powershell -NoProfile -Command "(Get-CimInstance Win32_Process | Where-Object { $_.Name -eq \"claude.exe\" -and $_.CommandLine -like \"*SELAH.md*\" } | Measure-Object).Count"'
```
Nothing printed (Mac, jb) or `0` (Windows) means free. An ssh error means not reachable, not free. The Mac line also matches a Mac helper started by `remote-worker.sh`. If something is still running, wait: lines it wrote while the laptop was down are **not** copied home later, so read its `PROGRESS.md` on that machine.

Then start only the free ones:
```bash
(setsid nohup bash "$S/lead-mac.sh"    >> "$S/gamelead/launch.log" 2>&1 &)
(setsid nohup bash "$S/q-shift.sh"     >> "$S/qbots/launch.log"    2>&1 &)
(setsid nohup bash "$S/selah-shift.sh" >> "$S/selah/launch.log"    2>&1 &)
```
Up when the lock is held (section 5), the far-machine check above shows a process, and the desks on the org chart go busy. A shift ends by writing `... shift ... ended; start the next one.` into its `PROGRESS.md`.

## 5. One look: what is up
```bash
pgrep -f '[k]htpm_strip_header' >/dev/null && echo "house UP" || echo "house DOWN"
pgrep -f '[c]pu_guard' >/dev/null && echo "cpu guard UP" || echo "cpu guard DOWN"
p=$(cat "$L/ear.txt" 2>/dev/null); [ -n "$p" ] && [ -d "/proc/$p" ] && echo "ear UP" || echo "ear DOWN"
for f in "$L/luna.lock" "$L/selah.lock" "$S/gamelead/lock" "$S/qbots/lock" "$S/selah/lock"; do
  flock -n "$f" true && s=DOWN || s=UP; echo "${f##*/.local/share/house-listener/} $s" | sed 's#.*/workers/##'
done
for p in $(pgrep -x claude); do readlink /proc/$p/cwd; done | grep -q 'house-listener/lucky$' && echo "Lucky UP" || echo "Lucky DOWN"
"$H/@.apps/org-chart/ops/+x/org_op.+x" tree
```
A lock that shows UP means the laptop's script is running, not that the far machine is doing good work: read the report.

## 6. Where the reports are
| Team | Short lines (`DONE:`, `ASK:`, `BLOCKED:`) | Longer |
|---|---|---|
| Lucky | `$L/lucky/PROGRESS.md` | brief: `$L/lucky/LEAD.md` |
| Game lead | `$L/game-dev/PROGRESS.md` | current brief `$S/gamelead/TASK.md`; `$L/game-dev/HANDOFF.md`; ideas in `clown/` folders |
| Q0 | `$L/q-team/PROGRESS.md` | `$S/qbots/LUNA-REPORT.md`, `PRESENTATION.md`, `NEXT.md` |
| Selah | `$L/selah-team/PROGRESS.md` | `$S/selah/REPORT.md` and `$L/selah-team/last-report.txt` after a shift ends (not there yet) |
| Workers | `$S/<name>/NOTES.md`, `log.txt` | |
| Luna | `$L/luna_report.txt`, `$L/notes.txt` (notes for the Boss) | |
| Boss | `$L/status.txt` (what Luna is told) | dated 17:02 inside; can be stale |

## 7. Open ASK and BLOCKED lines (snapshot)
Refresh: `grep -hE '^([0-9-]+ [0-9:]+ )?(ASK|BLOCKED):' "$L"/{lucky,game-dev,q-team,selah-team}/PROGRESS.md`. The files do not mark an ASK closed; "open" below is this writer's reading of the later lines.

| From | Open line, in short |
|---|---|
| Game lead | May a clone try fixes, in a copy, for two faults in the shared window program: a menu row needs two clicks; a second right-click on the same spot does nothing. |
| Game lead | Is `&.hq-apps/chat-hai` the chat room JB meant, and may the clown post there? |
| Q team | The held-out chat score (7/20 to 8/20) is no longer clean; Luna to review `concepts.pdl` and web parity in `docs/engine.js`. |
| Selah (BLOCKED) | On Windows the taskbar menu did not open from relay keys, twice; the bottom bar drew empty. |

Looks closed: the Luna, Selah and voice window restarts asked for up to 23:20 (all three have run since 23:21); portrait picture sheets on the Mac; `connect_op` and `json_parser` built in the Mac copy (chat-hai not tried after that); the hai code for Q0; the synonym cross-job check (10 words collide, so not for live use).

## 8. Not checked
- A real reboot followed by this page. Steps 1 to 6 were **not run** by the writer; only the status and far-machine checks were.
- Whether `claude -c` picks the right Boss and Lucky sessions after a reboot.
- Whether the house or the voice window come back by themselves at login.
- Voices by ear or with a live microphone.
- Ollama on the Mac, which Q0 prefers if it answers.
- The hourly crontab line on the laptop points at an older house path; it is not part of this restart and was not looked into.
