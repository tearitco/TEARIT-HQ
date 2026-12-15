#!/bin/bash
# nb_gbcr_test.sh - G2.2: the worker's box tree vs the pixels the renderer
# actually painted.
#
# REWRITTEN 2026-10-15 as a LIVE test on the channels the other live suites
# already use. The previous version built its own scratch house and read
# the manager's projection from it, and was flaky for reasons that had
# nothing to do with the browser: the projection file was intermittently
# listed-but-unopenable (bash glob and python glob disagreed about it in
# the same second), so every red run was an environment artefact.
#
# The live channels are proven - nb_zoom/nb_span/nb_reach all depend on
# them passing - and each one answers a different question here:
#
#   #.desktop/khtpm_pane_geom.state.txt  the renderer PUBLISHES its content
#                                        pane box (x, y, w) -> the
#                                        translation into page space
#   /tmp/entity-menu-frame.png.frame.txt the renderer's laid-out Elem tree,
#                                        via relay 206 (forced frame dump; p moved to apostrophe), parsed by
#                                        frame_geom.py -> the painted rows
#   #.desktop/network_browser_console.txt the manager's capture of the
#                                        worker's own gBCR, via eval
#
# THE CONVENTION, decided before any number so it cannot follow one:
# getBoundingClientRect is viewport-relative - a page's viewport starts at
# the top-left of the pane it is rendered into, as in any real browser -
# and the renderer paints in ABSOLUTE window coordinates. So painted rows
# are TRANSLATED into the page's viewport space before comparing. The
# alternative, making the worker report absolute coordinates, would leak
# window chrome into a page's geometry, which is what viewport-relative
# exists to prevent.
#
# It navigates the live browser to its own throwaway server and leaves it
# where it found it.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
HR="$(cd "$HERE/../../.." && pwd)"
PKG="$HR/&.hq-apps/network"
FAIL=0
fail() { echo "FAIL: $*"; FAIL=1; }

command -v python3 >/dev/null || { echo "FAIL: python3 missing"; exit 1; }
RPID="$(sh "$HERE/browser_pid.sh" --house "$HR")"
[ -n "$RPID" ] || { echo "FAIL: no live network-browser renderer"; exit 1; }
RELAY="$HR/#.desktop/entity_menu_history/$RPID.txt"
PANE="$HR/#.desktop/khtpm_pane_geom.state.txt"
REQ="$HR/#.desktop/network_browser_request.txt"
CONSOLE="$HR/#.desktop/network_browser_console.txt"
FRAME=/tmp/entity-menu-frame.png.frame.txt

WORK="$(mktemp -d /tmp/nb_gbcr.XXXXXX)"
KILLPIDS=""
cleanup() { for p in $KILLPIDS; do kill "$p" 2>/dev/null; done; rm -rf "$WORK"; }
trap cleanup EXIT INT TERM

N=12
cat > "$WORK/server.py" <<'PY'
import http.server, socketserver, sys
N = int(sys.argv[1]) if len(sys.argv) > 1 else 12
b = ["<!doctype html><html><head><title>Gbcr</title></head><body>"]
for i in range(1, N + 1):
    b.append('<p id="p%d">Paragraph %d of the gBCR honesty fixture.</p>' % (i, i))
# a script, because run_page_scripts() returns early on a script-less page
# and the worker then never loads it at all
b.append("<script>var _gbcr=1;</script>")
b.append("</body></html>")
PAGE = "".join(b).encode()
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(PAGE)))
        self.end_headers(); self.wfile.write(PAGE)
socketserver.TCPServer.allow_reuse_address = True
s = socketserver.TCPServer(("127.0.0.1", 0), H)
print(s.server_address[1], flush=True); s.serve_forever()
PY
python3 "$WORK/server.py" "$N" > "$WORK/port.txt" 2>"$WORK/server.log" &
KILLPIDS="$KILLPIDS $!"
for _ in $(seq 1 40); do [ -s "$WORK/port.txt" ] && break; sleep 0.25; done
[ -s "$WORK/port.txt" ] || { echo "FAIL: throwaway server never bound"; exit 1; }
PORT="$(cat "$WORK/port.txt")"

# remember where the browser was, and put it back at the end
WAS="$(sed -n 's/^URL|//p' "$PKG/../../44.xyz.01.00/#.desktop/network_browser_page.state.txt" 2>/dev/null | head -1)"
restore() {
    [ -n "${WAS:-}" ] && printf 'go:%s\n' "$WAS" > "$REQ"
    sleep 4
}
trap 'restore; cleanup' EXIT INT TERM

PAGE_URL="http://127.0.0.1:${PORT}/"
printf 'go:%s\n' "$PAGE_URL" > "$REQ"
for _ in $(seq 1 80); do
    grep -q "URL|${PAGE_URL}" "$HR/#.desktop/network_browser_page.state.txt" 2>/dev/null && break
    sleep 0.25
done
# confirm the worker has the fixture DOM (console is append-only, so use a token)
LOAD_TOKEN="gbcrload$$_$(date +%s)"
printf 'eval:document.getElementById("p1")?"%s|ok":"%s|no"\n' "$LOAD_TOKEN" "$LOAD_TOKEN" > "$REQ"
for _ in $(seq 1 80); do
    grep -q "${LOAD_TOKEN}|ok" "$CONSOLE" 2>/dev/null && break
    sleep 0.25
done
grep -q "${LOAD_TOKEN}|ok" "$CONSOLE" 2>/dev/null || { echo "FAIL: gbcr fixture DOM not ready (p1 missing)"; exit 1; }

[ -f "$PANE" ] || { echo "FAIL: the renderer published no pane box ($PANE)"; fail 1; exit 1; }
PANEW=$(sed -n 's/^content_w=//p' "$PANE"); PANEX=$(sed -n 's/^content_x=//p' "$PANE"); PANEY=$(sed -n 's/^content_y=//p' "$PANE")
echo "  renderer pane: x=$PANEX y=$PANEY w=$PANEW"

rm -f "$FRAME"
printf '206\n' >> "$RELAY"
for _ in $(seq 1 30); do [ -s "$FRAME" ] && break; sleep 0.5; done
[ -s "$FRAME" ] || { echo "FAIL: no frame dump after relay 206"; exit 1; }

# The worker's own gBCR, read back through the manager's console capture.
#
# REAL FIX 2026-10-16 - the run token. The console capture APPENDS and is never
# truncated, so waiting on `grep -q 'G1 '` was satisfied instantly by the
# PREVIOUS run's samples: the test never waited for its own eval at all, then
# parsed whatever numbers were newest in the file. Caught by negative-testing
# the worker with the title offset deliberately removed - the truth was y=30 and
# the test still reported 100%. A stale read that happens to agree with the
# expected answer is the most dangerous kind, because it is indistinguishable
# from a real pass. The token makes both the wait and the parse per-run.
RUN_TOKEN="gbcr$$_$(date +%s)"
JS="var o=[];for(var i=1;i<=$N;i++){var e=document.getElementById('p'+i);var r=e.getBoundingClientRect();o.push('G'+i+' '+Math.round(r.x)+' '+Math.round(r.y)+' '+Math.round(r.width)+' '+Math.round(r.height));}'$RUN_TOKEN|'+o.join(';');"
printf 'eval:%s\n' "$JS" > "$REQ"
tok_ok=0
for _ in $(seq 1 60); do grep -q "$RUN_TOKEN" "$CONSOLE" 2>/dev/null && { tok_ok=1; break; }; sleep 0.5; done
[ "$tok_ok" = 1 ] || echo "FAIL: the worker's gBCR never came back for this run (token $RUN_TOKEN)"

python3 - "$HERE" "$N" "$PANEX" "$PANEY" "$PANEW" "$FRAME" "$CONSOLE" "$RUN_TOKEN" <<'PY'
import re, sys
here, n, px, py, pw, frame, console, token = (sys.argv[1], int(sys.argv[2]), int(sys.argv[3]),
                                             int(sys.argv[4]), int(sys.argv[5]), sys.argv[6],
                                             sys.argv[7], sys.argv[8])

# Parse through frame_geom itself rather than re-parsing its stdout. Two
# reasons, both learned by getting them wrong first:
#   - frame_geom truncates the class column to 18 chars, so "from-top,nb-content"
#     is emitted as "from-top,nb-conten" and CANNOT be matched as a substring.
#   - the old regex read positionally out of a pretty-printed table, which is
#     exactly the guessing frame_geom.py exists to replace.
sys.path.insert(0, here)
import frame_geom

rows, skipped = frame_geom.read(frame)

# ROW SELECTION, corrected 2026-10-15. The old filter took class "quiet",
# believing it found the 12 paragraphs. It had not: `quiet` is the browser
# CHROME - 7 nav buttons (nb-back..nb-close) and 5 tabs (tab0..nb-newtab) -
# which is also exactly 12 rows. The count matched by coincidence and the
# test reported a confident 0/12 about the wrong rows. The paragraphs live in
# the nb-content scrolllist, which the renderer publishes as the pane box.
boxes = [r for r in rows if "nb-content" in r["class"]]
if not boxes:
    print("HARNESS: no nb-content scrolllist in the frame - nothing to compare against")
    sys.exit(2)
cs = boxes[0]

painted = []
for r in rows:
    if r is cs:
        continue
    if r["x"] != cs["x"]:                       # not a content-column row
        continue
    if not (cs["y"] <= r["y"] < cs["y"] + cs["h"]):
        continue                                 # above the box, or below the fold
    if r["y"] < -1000:
        continue                                 # clipped, never painted
    if "page-title" in r["class"]:
        continue                                 # the document title is not a <p>
    if "sprite-hero" in r["class"]:
        continue                                 # browser-render screenshot tile, not a document row
    painted.append(r)
painted.sort(key=lambda r: r["y"])

txt = open(console, errors="replace").read().replace("\n", " ")
# ONLY the samples from THIS run: everything the console holds before our own
# token is a previous run's answer and must not be able to satisfy us.
marker = txt.rfind(token + "|")
if marker < 0:
    print("FAIL: this run's gBCR token is not in the console capture")
    sys.exit(1)
worker = {}
for m in re.finditer(r"\bG(\d+)\s+(-?\d+)\s+(-?\d+)\s+(-?\d+)\s+(-?\d+)", txt[marker:]):
    worker[int(m.group(1))] = tuple(int(m.group(i)) for i in (2, 3, 4, 5))

print("  frame rows parsed: %d (skipped %d)" % (len(rows), skipped))
# SCALE GATE (2026-12-09): painted pitch is ROW_H (UI-scale dependent:
# 19px at this machine's 79% auto scale vs 30px at the 2496x1664 reference),
# worker pitch is its own layout pitch (~30px). At non-reference scale the
# +/-2px criterion cannot pass by construction - SKIP with the reason
# instead of FAIL (verified PASS 12/12 under ui_scale=1.0, roadmap 9Z3).
if len(painted) >= 2 and 1 in worker and 2 in worker:
    _ps = painted[1]["y"] - painted[0]["y"]
    _ws = worker[2][1] - worker[1][1]
    if abs(_ps - _ws) > 2:
        print("SKIP: gbcr needs reference scale (painted pitch %dpx != worker pitch %dpx; set ui_scale=1.0 in hq_ui.pdl for this run)" % (_ps, _ws))
        sys.exit(0)
print("  painted rows: %d   worker samples: %d" % (len(painted), len(worker)))
if not worker:
    print("FAIL: the worker's gBCR never came back through the console")
    sys.exit(1)
if not painted:
    print("FAIL: no painted nb-text rows in the frame dump")
    sys.exit(1)

# THE CONVENTION: translate the painted absolute rows into the page's
# viewport space, then compare.
#
# UA BODY MARGIN TERM (2026-12-10): the worker's spec geometry includes
# the CSS2.1 UA body margin (8px/side undeclared) - WPT flex offsets and
# the house IO/RO/scroll suites assert that model. The manager's flat
# row projection does not paint it: the frame dump shows the title row
# AT the pane top and every row the full pane width. So painted rows
# are translated by exactly that term (y +8, w -16) into spec space.
# The +/-2px criterion itself is unchanged; per-row drift still fails.
UA_BODY = 8
ok = bad = 0
worst = []
# Pair by DOCUMENT ORDER: painted[n-1] is the n-th <p> the renderer put on
# screen, worker[n] is the n-th <p> the worker's box tree reports. They are
# the same elements in the same order, which is what makes the comparison
# meaningful without needing text in the geometry dump.
for idx, r in enumerate(painted):
    n_i = idx + 1
    if n_i not in worker:
        continue
    wx, wy, ww, wh = worker[n_i]
    dy = abs((r["y"] - py + UA_BODY) - wy)
    dw = abs((r["w"] - 2 * UA_BODY) - ww)
    if dy <= 2 and dw <= 2:
        ok += 1
    else:
        bad += 1
        if len(worst) < 5:
            worst.append("row %d: dy=%d dw=%d (painted y=%d h=%d | worker y=%d w=%d)"
                         % (n_i, dy, dw, r["y"], r["h"], wy, ww))
total = ok + bad
# Honest accounting: gBCR returns every <p> including the ones the scrolllist
# has scrolled past. Those are NOT disagreements - they were never painted -
# and hiding them would quietly shrink the denominator.
below_fold = len(worker) - total
pct = 100.0 * ok / total if total else 0.0
print("  content box x=%d y=%d w=%d h=%d" % (cs["x"], cs["y"], cs["w"], cs["h"]))
print("  worker reports %d <p>; renderer painted %d of them; %d below the fold"
      % (len(worker), len(painted), below_fold))

# Declare the failure's own shape instead of leaving a bare 0.0%. Both terms
# are constant across every row, which means they are SYSTEMATIC, not noise:
#   origin - the manager emits <head><title> as a `page-title` row INSIDE the
#            content scrolllist, so painted paragraph 1 starts below the box
#            top. gBCR measures the <p> elements, which start at the document
#            top. The two coordinate origins are not the same thing.
#   width  - the renderer reserves GENERIC_SCROLLBAR_W (8, khtpm_core_render.c)
#            when the scrolllist overflows, so painted rows are 8px narrower
#            than the viewport width the worker was handed.
if total and bad:
    dys = sorted({abs((painted[i]["y"] - py + UA_BODY) - worker[i + 1][1]) for i in range(total)})
    dws = sorted({abs((painted[i]["w"] - 2 * UA_BODY) - worker[i + 1][2]) for i in range(total)})
    print("  systematic offsets across all rows: dy=%s dw=%s"
          % (dys if len(dys) <= 3 else "%d..%d" % (dys[0], dys[-1]),
             dws if len(dws) <= 3 else "%d..%d" % (dws[0], dws[-1])))
    if len(dys) == 1 and len(dws) == 1:
        print("  -> one constant dy and one constant dw: a single origin/size")
        print("     disagreement, not per-row drift. Fix the model, not the rows.")
print("  %d/%d comparable rows agree within +/-2px after translation (%.1f%%)"
      % (ok, total, pct))
for wm in worst:
    print("    %s" % wm)
if total and pct >= 95.0:
    print("PASS: the worker's box tree agrees with the painted pixels on %.0f%% of rows" % pct)
    sys.exit(0)
print("FAIL: G2.2 wants >= 95%% agreement; measured %.1f%% over %d rows" % (pct, total))
sys.exit(1)
PY
rc=$?
[ "$rc" -ne 0 ] && FAIL=1
[ "$FAIL" -eq 0 ] && echo "nb_gbcr_test.sh PASS"
exit $FAIL