#!/bin/bash
# nb_display_none_proj_test.sh - display:none subtrees must not project RENDER rows.
#
# 9.16 defect 2: projected rows did not skip display:none for page-created
# elements. This gate asserts hidden parsed and JS-created elements emit no
# TEXT/LINK rows, while visible siblings still render.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
PKG="$(cd "$HERE/.." && pwd)"
WORKER="$PKG/ops/+x/nb_js_worker.+x"
FAIL=0

command -v python3 >/dev/null || { echo "FAIL: python3 missing"; exit 1; }
[ -x "$WORKER" ] || { echo "FAIL: worker binary missing at $WORKER"; exit 1; }
[ -f "$HERE/nb_probe.py" ] || { echo "FAIL: harness missing at $HERE/nb_probe.py"; exit 1; }

WORK="$(mktemp -d /tmp/nb_display_none_proj.XXXXXX)"
trap 'rm -rf "$WORK"' EXIT INT TERM

printf '/*nbjs-script-boundary*/\nconsole.log("LOADOK");\n' > "$WORK/page.js"

python3 - "$WORK/dom.txt" <<'PY'
import sys
rows = [
    "N|#document|||0||0|",
    "D",
    "N|html|||0||4|html",
    "D",
    "N|head|||0||4|head",
    "D",
    "N|title|||0||5|title",
    "U",
    "N|body|||0||4|body",
    "D",
    "N|p|vis||12|visible text|10|p id=\"vis\"",
    "N|p|hid||11|hidden text|31|p id=\"hid\" style=\"display:none\"",
    "N|div|host||0||13|div id=\"host\"",
    "U",
    "U",
    "U",
]
open(sys.argv[1], "w").write("\n".join(rows) + "\n")
PY

cat > "$WORK/probe.js" <<'PROBE'
(function(){
  var pass=0,total=0;
  function check(n,g,w){ total++; if(String(g)===String(w)){pass++; console.log('DN_TESTOK '+n);} else {console.log('DN_TESTFAIL '+n+' got='+g+' want='+w);} }
  var host=document.getElementById('host');
  var el=document.createElement('p');
  el.id='js-hid';
  el.setAttribute('style','display:none');
  el.textContent='js hidden';
  host.appendChild(el);
  var vis2=document.createElement('p');
  vis2.id='js-vis';
  vis2.textContent='js visible';
  host.appendChild(vis2);
  check('hid-computed', getComputedStyle(document.getElementById('hid')).display, 'none');
  check('js-hid-computed', getComputedStyle(el).display, 'none');
  console.log('DN_TESTRESULT '+pass+'/'+total);
  return 'DN_TESTDONE';
})();
PROBE

python3 "$HERE/nb_probe.py" \
    --worker "$WORKER" --page "$WORK/page.js" --dom "$WORK/dom.txt" \
    --href https://example.invalid/ --title dn:fixture \
    --probe "$WORK/probe.js" --console "$WORK/console.txt" \
    --load-timeout 30 --eval-timeout 60 --drain-ms 2000 > "$WORK/out.json" 2> "$WORK/err.log" \
    || { echo "FAIL: harness could not complete the probe"; sed -n '1,30p' "$WORK/err.log"; exit 1; }

grep -q '^=>DN_TESTDONE' "$WORK/console.txt" \
    || { echo "FAIL: the probe never completed"; sed -n '1,40p' "$WORK/console.txt"; sed -n '1,30p' "$WORK/err.log"; exit 1; }
grep -q '^LOG|DN_TESTRESULT 2/2' "$WORK/console.txt" \
    || { echo "FAIL: not every JS assertion held"; grep '^LOG|DN_TESTFAIL' "$WORK/console.txt"; FAIL=1; }

python3 - "$WORK/out.json" <<'PY' || FAIL=1
import json, sys
d = json.load(open(sys.argv[1]))
renders = [f for f in d.get('frames', []) if isinstance(f,str) and f.startswith('RENDER\n')]
if not renders:
    print('FAIL: no RENDER frame'); raise SystemExit(1)
rows = [l for l in renders[-1].split('\n')[1:] if l]
bad = []
joined = '\n'.join(rows)
if 'hidden text' in joined: bad.append('parsed display:none text projected')
if 'js hidden' in joined: bad.append('js-created display:none text projected')
if 'visible text' not in joined: bad.append('visible parsed text missing')
if 'js visible' not in joined: bad.append('visible js-created text missing')
if bad:
    print('FAIL: display:none projection wrong')
    for b in bad: print('  '+b)
    print('  rows: ' + ' ; '.join(rows))
    raise SystemExit(1)
print('post-JS rows: hidden omitted, visible present')
PY

if [ "$FAIL" -eq 0 ]; then
    echo "nb_display_none_proj_test.sh PASS (2/2 + rows)"
else
    echo "nb_display_none_proj_test.sh FAIL"
fi
exit $FAIL
