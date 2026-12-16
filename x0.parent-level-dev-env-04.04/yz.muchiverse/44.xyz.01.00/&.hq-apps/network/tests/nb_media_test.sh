#!/bin/sh
# nb_media_test.sh - G2.5: @media rules apply based on the viewport.
#
# The page is laid out with a known viewport (the manager passes content
# width on LOAD). @media (min-width/max-width) rules matching that
# viewport must affect layout; rules that do not match must not.
#
# Usage: sh nb_media_test.sh
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
HR="$(cd "$HERE/../../.." && pwd)"
PKG="$HR/&.hq-apps/network"
REQ="$HR/#.desktop/network_browser_request.txt"
CONSOLE="$HR/#.desktop/network_browser_console.txt"
WORK=/tmp/nb_media_test
FAIL=0
note() { printf '%s\n' "$*"; }
fail() { echo "FAIL: $*"; FAIL=1; }

PID="$(sh "$HERE/browser_pid.sh")"
[ -n "$PID" ] || { echo "FAIL: no live network-browser renderer"; exit 1; }

WAS="$(sed -n 's/^URL|//p' "$HR/#.desktop/network_browser_page.state.txt" 2>/dev/null | head -1)"
restore() { [ -n "${WAS:-}" ] && printf 'go:%s\n' "$WAS" > "$REQ"; sleep 4; }
trap 'restore' EXIT INT TERM

rm -rf "$WORK"; mkdir -p "$WORK"

cat > "$WORK/server.py" <<'PY'
import http.server, socketserver
PAGE = (b'<!doctype html><html><head><title>Media</title>'
        b'<style>'
        b'#a{width:100px;height:10px;display:block;}'
        b'#b{width:100px;height:10px;display:block;}'
        b'#c{width:100px;height:10px;display:block;}'
        b'@media (min-width: 2px){#a{width:220px;}}'
        b'@media (min-width: 99999px){#b{width:220px;}}'
        b'@media (max-width: 99999px){#c{width:220px;}}'
        b'</style></head><body>'
        b'<div id="a">A</div>'
        b'<div id="b">B</div>'
        b'<div id="c">C</div>'
        b'<script>var _m=1;</script></body></html>')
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
python3 "$WORK/server.py" > "$WORK/port.txt" 2>"$WORK/server.log" &
SRV=$!
trap 'kill $SRV 2>/dev/null; restore' EXIT INT TERM
i=0; while [ ! -s "$WORK/port.txt" ] && [ $i -lt 40 ]; do sleep 0.25; i=$((i+1)); done
[ -s "$WORK/port.txt" ] || { echo "FAIL: throwaway server never bound"; exit 1; }
PORT="$(cat "$WORK/port.txt")"

TOK="media$$_$(date +%s)"
printf 'go:http://127.0.0.1:%s/\n' "$PORT" > "$REQ"
sleep 6

printf 'eval:console.log("%s "+JSON.stringify(["a","b","c"].map(function(i){var e=document.getElementById(i);if(!e)return null;var r=e.getBoundingClientRect();return Math.round(r.width);})))\n' "$TOK" > "$REQ"
n=0
while ! grep -q "$TOK" "$CONSOLE" 2>/dev/null && [ $n -lt 60 ]; do sleep 0.5; n=$((n+1)); done
RAW="$(grep -o "$TOK .*" "$CONSOLE" 2>/dev/null | tail -1 | cut -d' ' -f2-)"
[ -n "$RAW" ] || { echo "FAIL: this run's sample never arrived (token $TOK)"; exit 1; }

echo "$RAW" > "$WORK/raw.json"
python3 - "$WORK/raw.json" <<'PY'
import json, sys
rows = json.load(open(sys.argv[1]))
if not rows or any(r is None for r in rows):
    print("FAIL: elements not found (%r)" % (rows,))
    sys.exit(1)
aw, bw, cw = rows
print("  measured width: a=%d b=%d c=%d" % (aw,bw,cw))
bad = 0
if aw < 180:
    print("  -> FAIL: min-width:2px rule did not apply (a.w=%d expected ~220)" % aw); bad += 1
else:
    print("  -> ok: min-width:2px applied")
if bw > 140:
    print("  -> FAIL: min-width:99999px rule applied unexpectedly (b.w=%d expected ~100)" % bw); bad += 1
else:
    print("  -> ok: min-width:99999px did not apply")
if cw < 180:
    print("  -> FAIL: max-width:99999px rule did not apply (c.w=%d expected ~220)" % cw); bad += 1
else:
    print("  -> ok: max-width:99999px applied")
if bad:
    sys.exit(1)
print("PASS: G2.5 @media min/max-width rules apply by viewport")
PY
STATUS=$?
exit $STATUS
