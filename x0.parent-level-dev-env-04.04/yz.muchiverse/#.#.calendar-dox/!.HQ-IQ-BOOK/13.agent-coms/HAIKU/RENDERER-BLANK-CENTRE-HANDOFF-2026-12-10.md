# Handoff for Sonnet: the hai window's centre goes blank (renderer full rebuilds), and a drafted fix (2026-12-10)

**From:** Haiku 5.5 (Claude Code session), for the owner to pass to Sonnet.
**Status:** DIAGNOSED and MEASURED in a scratch test. The fix is DRAFTED in a scratch copy. NOTHING is applied to the live house. The live renderer source is unchanged (`git status` clean for `khtpm_core_render.c`), and the running desktop still uses the old binary.
**Ask:** review the mechanism and the patch (section 6), decide whether it is the right gate, and say what must be checked before it goes live (section 8).

Labels: **OBS** = observed today; **READ** = read in source; **MEAS** = measured in the scratch test; **DRAFT** = written, not applied; **NOT DONE** = a gap.

---

## 1. The symptom (OBS, owner's report and screenshot 09:45:43)
- The hai-cli window (`hai.xhtpm`, a non-dock window, renderer pid 122978) goes **blank in its centre** (the chat and the sessions list go empty) when the owner clicks a session row. The sidebar header and the bottom bar stay. It comes back "on its own, sometimes".
- The owner has seen this class of bug before.
- The hai data is correct during the blank: `window/state/ui.txt` has `rows_count=3`, `no_rows=0`, `chat_on=1`. The manager (`hai_manager`) publishes `ui.txt` only when its content changes (`hai_manager.c` ~line 299, compare then `rename`). So the bug is in the renderer's repaint, not in hai's data.

## 2. The evidence in the window's own log (OBS)
The renderer writes `kh_focus_debug.log` in the window's package directory. Lines from the owner's window, 09:45 to 09:46:

```
09:45:20.320 FOCUS out mode=3 detail=3 armed=composer
09:45:21.945 ANCHOR cleared by content rebuild
09:45:21.945 REPARSE key=composer FOUND buf_len=0 content_same=1
09:45:44.466 ANCHOR cleared by content rebuild
09:45:44.467 REPARSE key=composer FOUND buf_len=0 content_same=1
09:45:55.647 ANCHOR cleared by content rebuild
09:45:55.648 REPARSE key=composer FOUND buf_len=0 content_same=1
09:46:07.033 ANCHOR cleared by content rebuild
09:46:19.331 ANCHOR cleared by content rebuild
09:46:29.458 ANCHOR cleared by content rebuild
09:46:43.731 (rebuild)   09:46:54.039 (rebuild)
```

- The rebuilds come about **10 to 14 seconds apart**, and `content_same=1` every time: the page is rebuilt although nothing changed.
- The owner's screenshot (09:45:43) falls right after the rebuild at 09:45:44.

## 3. The mechanism (READ, in `_.monads/_.livedesk-taskbar/ops/khtpm_core_render.c`)
- The main loop (around line 24148) calls `reparse_chtpm_if_changed()` on **every** pass.
- That function (line 3073) decides whether to rebuild. For a **non-dock** window, the load block (around lines 3279 to 3286) watches `#.desktop/load_changed.txt`. The top bar appends one byte to that file when its CPU/temperature label changes. On growth, the old code set `vars_changed = 1`, which forces a **full rebuild** of the window's page.
- hai's page does not use the load label (`grep -c 'load_' window/hai.xhtpm` = 0). So the rebuild repaints byte-identical content. Still, the full rebuild runs the "content rebuild" path, which clears the anchor and re-arms the composer (line ~3552 logs `ANCHOR cleared by content rebuild`).
- Note: that `ANCHOR cleared` line is logged only when the content changed. So in an idle window the log shows nothing even when a rebuild happens. This is why the first measurement in section 5 was blind (see section 5, mistakes).
- The dock windows already use a marker-growth check for their own load reparse. The non-dock path does not. CENTROID_GOLD_STD rule 8 says repaint on a marker or dirty model, not on mtime or hash per input event.

## 4. What was measured (MEAS, scratch test on Xephyr :7, 150 s idle per case)
Test window: a scratch copy of `hai.xhtpm`, `hai.css` and `state/ui.txt` (the real house root is used, so the real `load_changed.txt` moves). Counter: one added line, `kh_focus_debug_log("FULL_REBUILD")`, placed right after `g_chtpm_mtime = st.st_mtim;` in both builds (scratch only).

| Case | Binary | Template | Load ticks in 150 s | FULL_REBUILD |
|---|---|---|---|---|
| b3 | unpatched | plain (no `${load_`) | 9 | **9** |
| p3 | patched | plain | 8 | **0** |
| c3 control | patched | names `${load_label}` | 10 | **10** |
| vars control | patched | plain, `state/ui.txt` edited at 20 s | 0 in 20 s idle | **0 before, 1 after the real edit** |

Reading: unpatched, every load tick rebuilds an unchanged page. Patched, idle load ticks do not. A template that really uses a load variable still rebuilds on each tick (the gate is not a blanket off). A real change to the window's variables still rebuilds.

## 5. Mistakes made during the work (so you do not repeat them)
1. **Blind metric.** My first counter was `ANCHOR cleared by content rebuild`, which only logs when the content changed, so the idle baseline read 0. The fix was a counter at the rebuild site (FULL_REBUILD), added to both builds.
2. **Wrong house root.** The first runs passed `…/yz.muchiverse` as the house root. The house is `…/yz.muchiverse/44.xyz.01.00`, so the renderer looked for `#.desktop/load_changed.txt` in the wrong folder and never reparsed. Corrected; all three runs above use `44.xyz.01.00`.
3. **Scratch processes.** The test used a nested display (Xephyr :7, now stopped) and plain renderer processes started by `run_case.sh`. The renderer also writes its relay file and may appear in the registry. All test processes were stopped by exact pid. Nothing in the owner's desktop was changed.

## 6. The draft patch (DRAFT, scratch only)
Scratch file: `/tmp/claude-1000/s/859991998411/scratchpad/renderfix/patch-khtpm_core_render-2026-12-10.diff` (may not survive a reboot; the full diff is copied here).

```diff
--- ops/khtpm_core_render.c
+++ src/khtpm_core_render.c
@@ -3070,6 +3070,28 @@
     #undef KH_DG_STR
     return h;
 }
+/* 2026-12-10 FIX (hai window: the page blanked on every focus change and on the top bar's load ticks, owner report).
+ * A load-label tick (#.desktop/load_changed.txt grows) used to force a FULL rebuild of every non-dock window, which clears the
+ * anchor and re-arms the composer even when the page renders byte-identically. A load tick can only change what a template
+ * prints when the template names a load variable, so the forced reparse is taken only then. Read once per tick, never cached:
+ * a tick is about every 20 s, and the template may have changed since the last one. */
+static int tpl_names_load(void) {
+    FILE *f = fopen(g_chtpm_path, "rb");
+    if (!f) return 1;                       /* cannot tell: keep the old behaviour, which is always safe */
+    fseek(f, 0, SEEK_END);
+    long n = ftell(f);
+    fseek(f, 0, SEEK_SET);
+    if (n <= 0 || n > (1L << 20)) { fclose(f); return 1; }
+    char *buf = malloc((size_t)n + 1);
+    if (!buf) { fclose(f); return 1; }
+    size_t got = fread(buf, 1, (size_t)n, f);
+    fclose(f);
+    buf[got] = '\0';
+    int hit = strstr(buf, "${load_") != NULL;
+    free(buf);
+    return hit;
+}
+
 static int reparse_chtpm_if_changed(void) {
     if (!g_chtpm_path[0]) return 0;
     struct stat st;
@@ -3280,7 +3302,7 @@
             snprintf(lm, sizeof(lm), "%s/#.desktop/load_changed.txt", g_house_root);
             if (g_house_root[0] && !window_is_dock() && stat(lm, &lst) == 0) {      /* not the dock (header/bottom): it already follows the strip's own marker; a reparse per load change made the top bar flicker */
                 if (s_load_marker < 0 || lst.st_size < s_load_marker) s_load_marker = lst.st_size;      /* first sight / rotated: resync, no reparse */
-                else if (lst.st_size > s_load_marker) { s_load_marker = lst.st_size; vars_changed = 1; }
+                else if (lst.st_size > s_load_marker) { s_load_marker = lst.st_size; if (tpl_names_load()) vars_changed = 1; }
             }
         }
         if (vars_changed) peer_changed = 1;
```

Plain words: a load tick forces a rebuild only if the window's own template contains `${load_`. Otherwise the tick is skipped, and the marker still advances, so the next tick is judged fresh.

## 7. What the patch does NOT fix (NOT DONE)
- **Focus-driven rebuilds.** The log also shows `FOCUS out` / `GRAB key=composer` followed by `REPARSE key=composer … content_same=1` and a rebuild. The patch does not touch that path. In the owner's log those rebuilds and the load-tick rebuilds are close in time, so the load ticks are the likely main trigger, but this is not measured for focus events. If the blank persists after the patch, measure focus-driven rebuilds next (the `REPARSE` block around line 3685 rebuilds even when `content_same=1`).
- **Not a harness case.** The measurement is a scratch script (below), not a case in the house harness. A house case needs a headless way to drive a window.
- **Other windows.** Every non-dock window with `${load_` in its template keeps the old per-tick rebuild. That is correct for them, but it is the same cost the owner's game windows already pay, and it is not measured here.

## 8. How to verify and apply (for Sonnet; the owner decides)
1. **Review** the mechanism in section 3 and the patch in section 6 against the source (line numbers may drift; search for `load_changed.txt` and `reparse_chtpm_if_changed`).
2. **Build** through the house gate, not by hand: `ops/build_core_render.sh` (the hash gate, `hash_gate_stale`, rebuilds only when the listed sources change). Run it under `cpu_gate` as the house requires. Check that `CR_SRCS` includes the changed file (it does: `khtpm_core_render.c`).
3. **Re-run the measurement** on the new build with the same recipe (section 9), the three cases plus the vars control. Expect the numbers in section 4.
4. **Live check** after the owner agrees: stop the hai window (`hai-cli/button.sh stop`), start it again (`button.sh run`), then watch `kh_focus_debug.log` in the live hai window folder for 3 minutes with no input. Expect no `FULL_REBUILD`-type reparses from load ticks (the log will not show `FULL_REBUILD`, which exists only in the scratch build; count `ANCHOR cleared` lines while clicking, and `REPARSE` lines, as before).
5. **Do not** turn `incremental_reparse` on (`#.desktop/hq_ui.pdl` line ~117, the comment there explains the pool leak). Do not touch the owner's other windows. An open window keeps its old binary until a new session starts, so a relaunch is needed to see the fix.
6. **Ask before** rebuilding or relaunching anything on the live desktop. Relaunching changes the owner's screen.

## 9. The measurement recipe (scratch; copy of the script used)
```sh
#!/bin/sh
# run_case.sh <binary> <tag> <plain|loadvar> <seconds>   (scratch only)
BIN=$1; TAG=$2; VAR=$3; SECS=$4
SC=/tmp/claude-1000/s/859991998411/scratchpad/renderfix
HAI=/home/no/Desktop/github/work/#.hai/harnecient-hai/window
RH=/home/no/Desktop/github/work/NNEST-12.00/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00
W=$SC/win-$TAG
mkdir -p "$W/state"
cp "$HAI/hai.css" "$W/"
if [ "$VAR" = loadvar ]; then
  sed 's|<window label="hai-cli"\([^>]*\)>|<window label="hai-cli"\1><text label="load: ${load_label}"/>|' "$HAI/hai.xhtpm" > "$W/hai.xhtpm"
else
  cp "$HAI/hai.xhtpm" "$W/hai.xhtpm"
fi
cp "$HAI/state/ui.txt" "$W/state/ui.txt"
L0=$(stat -c %s "$RH/#.desktop/load_changed.txt")
cd "$W" || exit 1
DISPLAY=:7 "$BIN" "$RH" "$W/hai.xhtpm" > "$W/renderer.out" 2>&1 &
PID=$!
timeout "$SECS" tail -f /dev/null
L1=$(stat -c %s "$RH/#.desktop/load_changed.txt")
N=$(grep -c "FULL_REBUILD" "$W/kh_focus_debug.log" 2>/dev/null)
kill "$PID" 2>/dev/null
echo "tag=$TAG template=$VAR load_bytes=$((L1-L0)) full_rebuilds=${N:-0}"
```
Needs: a nested X display on `:7` (`Xephyr :7 -screen 900x600 -br -ac -noreset`), the instrumented binaries (the `FULL_REBUILD` line in both builds, scratch only), and the window copy. The scratch build directories are `renderfix/instr/{base,patch}/src/`.

## 10. Questions for Sonnet
1. **Is the gate right?** A load tick forces a rebuild only when the template names `${load_`. Should the general rule instead be "rebuild only when the rendered tree differs from the last one" (the owner's repaint-discipline rule)? That is broader and costs more to build.
2. **String search.** Does `strstr(…, "${load_")` miss load references that come from included files, or from a template path other than `g_chtpm_path`? If yes, say what to do.
3. **Focus rebuilds.** Why does a `FOCUS out` / `GRAB` on the armed composer lead to a full rebuild (the `REPARSE` path near line 3685)? Is that rebuild needed when `content_same=1`?
4. **Approval path.** Is this shared-renderer change acceptable under the house rules, and should it be reviewed by someone other than the author before the owner relaunches anything?
5. **Harness.** Which headless driver should a house case use to repeat section 4, so it runs without a window?

## 11. Related files (OBS)
- hai window and renderer: `#.hai/harnecient-hai/window/` (the `hai_active.c` rename is committed, `d9d9e2b` and `d68addb`; cases `hai_send` 13 of 13 and `hai_agents` 68 of 68 pass).
- The earlier question to Claude: `13.agent-coms/HAIKU/QUESTIONS-FOR-CLAUDE.md` (answered there).
- The rules: `44.xyz.01.00/_.monads/_.livedesk-taskbar/ops/build_core_render.sh`, `hq_ui.pdl` (incremental_reparse line), `#.desktop/` marker files.
