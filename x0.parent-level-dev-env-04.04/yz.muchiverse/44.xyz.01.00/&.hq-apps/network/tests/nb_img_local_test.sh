#!/bin/bash
# nb_img_local_test.sh - IMG1 local image end-to-end (red/green).
#
# Contract: a local <img src="file://..."> in a local HTML page becomes a
# visible sprite-backed IMG row in page.state (manager media pipeline decodes
# it into #.desktop/nb_sprites/mN/sprite.csv) and the projection references it.
# No network. Runs against a scratch house.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
PKG="$(cd "$HERE/.." && pwd)"
MANAGER="$PKG/+x/network_browser_manager.+x"
MEDIA="$PKG/ops/+x/nb_media_to_sprite.+x"
WORK=/tmp/nb_img_local_test
FAIL=0
fail() { echo "FAIL: $*"; FAIL=1; }
note() { printf '%s\n' "$*"; }
[ -x "$MANAGER" ] || { echo "FAIL: manager not built ($MANAGER)"; exit 1; }
[ -x "$MEDIA" ] || { echo "FAIL: media op not built ($MEDIA)"; exit 1; }

KILLPIDS=""
cleanup() { for p in $KILLPIDS; do kill "$p" 2>/dev/null; done; }
trap cleanup EXIT INT TERM

rm -rf "$WORK"; mkdir -p "$WORK"
S="$WORK/house"; mkdir -p "$S/#.desktop" "$S/&.hq-apps/network/tmp" "$S/&.hq-apps/network/ops/+x"
# manager expects media op at <package_dir>/ops/+x/nb_media_to_sprite.+x
cp "$MEDIA" "$S/&.hq-apps/network/ops/+x/nb_media_to_sprite.+x"
chmod +x "$S/&.hq-apps/network/ops/+x/nb_media_to_sprite.+x"
# provide the package dir structure the manager resolves from house
mkdir -p "$S/&.hq-apps/network"
ln -s "$PKG/ops" "$S/&.hq-apps/network/ops_real" 2>/dev/null || true

UI="$S/#.desktop/network-browser-hq_ui.txt"
REQ="$S/#.desktop/network_browser_request.txt"
PF="$S/#.desktop/network_browser_page.state.txt"

# local fixture image (repo PNG) + local HTML page
IMG_SRC="$PKG/../_.monads/_.cursword/entities/cursword/anim/frame_01.png"
[ -f "$IMG_SRC" ] || IMG_SRC="$PKG/../../_.monads/_.cursword/entities/cursword/anim/frame_01.png"
[ -f "$IMG_SRC" ] || { echo "FAIL: fixture png missing"; exit 1; }
cp "$IMG_SRC" "$WORK/pix.png"
cat > "$WORK/page.html" <<HTML
<html><head><title>ImgLocal</title></head>
<body><p>before</p><img src="file://$WORK/pix.png" alt="pix"><p>after</p></body></html>
HTML

# start manager on scratch house (ui mode, like download test)
"$MANAGER" "$S" "$PKG" ui >/tmp/nb_img_local_manager.out 2>&1 &
MPID=$!; KILLPIDS="$KILLPIDS $MPID"

# wait for manager to come up
for _ in $(seq 1 80); do grep -q 'status=' "$UI" 2>/dev/null && break; sleep 0.25; done
grep -q 'status=' "$UI" 2>/dev/null || { echo "FAIL: manager did not start (no ui status)"; tail -30 /tmp/nb_img_local_manager.out; exit 1; }

# navigate to local page
printf 'go:file://%s\n' "$WORK/page.html" > "$REQ"
ok=0
for _ in $(seq 1 60); do
  if grep -q "^URL|file://$WORK/page.html$" "$PF" 2>/dev/null \
     && grep -q "status=Status: ready" "$UI" 2>/dev/null; then ok=1; break; fi
  sleep 0.5
done
[ "$ok" = "1" ] || { echo "FAIL: page did not become ready"; echo "--- ui ---"; tail -20 "$UI"; echo "--- state ---"; tail -40 "$PF"; echo "--- mgr ---"; tail -30 /tmp/nb_img_local_manager.out; exit 1; }

note "== page.state IMG rows =="
grep '^IMG|' "$PF" || true
grep '^MEDIA|' "$PF" || true

# Assert: a sprite-backed IMG row exists (manager converted media to sprite dir)
if grep -q '^IMG|.*/#.desktop/nb_sprites/m[0-9][0-9]*|' "$PF" 2>/dev/null; then
  note "PASS: sprite-backed IMG row present"
else
  # also accept decoded/local sprite path form
  if grep -q '^IMG|.*sprite.*|pix' "$PF" 2>/dev/null; then
    note "PASS: IMG row present (sprite path)"
  else
    fail "no sprite-backed IMG row in page.state"
  fi
fi

# Assert: sprite.csv was actually produced
SPRITE="$(ls "$S"/#.desktop/nb_sprites/m*/sprite.csv 2>/dev/null | head -1)"
if [ -n "$SPRITE" ] && [ -f "$SPRITE" ]; then
  note "PASS: sprite.csv exists: $SPRITE"
else
  fail "no sprite.csv produced under $S/#.desktop/nb_sprites/"
fi

# Assert: projection references the sprite (ui mode writes ui.txt; chtpm mode writes .chtpm)
if grep -q '_sprite=' "$UI" 2>/dev/null; then
  note "PASS: ui projection contains sprite reference"
elif [ -f "$S/&.hq-apps/network/network-browser-hq.chtpm" ] && grep -q 'sprite=' "$S/&.hq-apps/network/network-browser-hq.chtpm"; then
  note "PASS: chtpm projection contains sprite reference"
else
  fail "projection missing sprite reference"
fi

# Assert: alt/label survived
if grep -q 'pix' "$PF" 2>/dev/null; then
  note "PASS: alt text present"
else
  fail "alt text missing from page.state"
fi

# ---- HTTP case (local throwaway server, no external net) -------------
note "== HTTP image fetch =="
command -v python3 >/dev/null || { echo "SKIP: python3 missing for http case"; echo "nb_img_local_test.sh PASS"; exit 0; }
cat > "$WORK/server.py" <<'PY'
import http.server, socketserver, os, sys
ROOT = sys.argv[2] if len(sys.argv) > 2 else '.'
class H(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *a): pass
    def translate_path(self, path):
        name = path.split('?',1)[0].split('#',1)[0].lstrip('/')
        if not name: name = 'index.html'
        return os.path.join(ROOT, name)
socketserver.TCPServer.allow_reuse_address = True
with socketserver.TCPServer(("127.0.0.1", 0), H) as httpd:
    print(httpd.server_address[1], flush=True)
    httpd.serve_forever()
PY
cp "$WORK/pix.png" "$WORK/pix2.png"
cat > "$WORK/page2.html" <<HTML
<html><head><title>ImgHttp</title></head>
<body><p>hbefore</p><img src="/pix2.png" alt="httpix"><p>hafter</p></body></html>
HTML
python3 "$WORK/server.py" 0 "$WORK" > "$WORK/port.txt" 2>"$WORK/server.err" &
SPID=$!; KILLPIDS="$KILLPIDS $SPID"
PORT=""
for _ in $(seq 1 40); do PORT="$(head -1 "$WORK/port.txt" 2>/dev/null)"; [ -n "$PORT" ] && break; sleep 0.25; done
[ -n "$PORT" ] || { fail "http test server never reported a port"; PORT=""; }

if [ -n "$PORT" ]; then
  printf 'go:http://127.0.0.1:%s/page2.html\n' "$PORT" > "$REQ"
  ok=0
  for _ in $(seq 1 80); do
    if grep -q "^URL|http://127.0.0.1:${PORT}/page2.html$" "$PF" 2>/dev/null \
       && grep -q "status=Status: ready" "$UI" 2>/dev/null; then ok=1; break; fi
    sleep 0.5
  done
  if [ "$ok" != "1" ]; then
    fail "http image page did not become ready"
  else
    grep '^IMG|' "$PF" || true
    if grep -q '^IMG|.*/#.desktop/nb_sprites/m[0-9][0-9]*|' "$PF" 2>/dev/null; then
      note "PASS: http image became sprite-backed IMG row"
    else
      fail "http image not sprite-backed"
    fi
    if ls "$S"/#.desktop/nb_sprites/m*/sprite.csv >/dev/null 2>&1; then
      note "PASS: sprite.csv exists after http image"
    else
      fail "no sprite.csv after http image"
    fi
    if grep -q 'httpix' "$PF" 2>/dev/null; then
      note "PASS: http image alt text present"
    else
      fail "http image alt text missing"
    fi
  fi
fi

# ---- multi + data: + broken image (local) ----------------------------
note "== IMG2 multi/data/broken =="
cp "$WORK/pix.png" "$WORK/pix3.png"
# data URL from the existing png
DATAURL="data:image/png;base64,$(base64 < "$WORK/pix.png" | tr -d '\n')"
cat > "$WORK/page3.html" <<HTML
<html><head><title>Img2</title></head>
<body>
<p>m1</p><img src="file://$WORK/pix.png" alt="one">
<p>m2</p><img src="file://$WORK/pix3.png" alt="two">
<p>m3</p><img src="$DATAURL" alt="dataimg">
<p>m4</p><img src="file://$WORK/nope-missing.png" alt="broken">
<p>m5</p>
</body></html>
HTML
printf 'go:file://%s\n' "$WORK/page3.html" > "$REQ"
ok=0
for _ in $(seq 1 80); do
  if grep -q "^URL|file://$WORK/page3.html$" "$PF" 2>/dev/null \
     && grep -q "status=Status: ready" "$UI" 2>/dev/null; then ok=1; break; fi
  sleep 0.5
done
if [ "$ok" != "1" ]; then
  fail "IMG2 page did not become ready"
else
  grep '^IMG|' "$PF" || true
  NIMG=$(grep -c '^IMG|.*/#.desktop/nb_sprites/m[0-9][0-9]*|' "$PF" 2>/dev/null || echo 0)
  if [ "$NIMG" -ge 3 ]; then
    note "PASS: multiple/data images sprite-backed ($NIMG rows)"
  else
    fail "expected >=3 sprite-backed IMG rows, got $NIMG"
  fi
  if grep -q 'one' "$PF" && grep -q 'two' "$PF"; then
    note "PASS: multiple image alts present"
  else
    fail "missing image alts for multiple images"
  fi
  if grep -q 'dataimg' "$PF"; then
    note "PASS: data: image alt present"
  else
    fail "data: image alt missing"
  fi
  # broken image should still produce a row/placeholder (manager writes placeholder sprite)
  if grep -q 'broken' "$PF"; then
    note "PASS: broken image alt/row present (placeholder path)"
  else
    fail "broken image missing (no placeholder row)"
  fi
fi

# ---- VIDEO row + poster sprite (local) --------------------------------
note "== VID1 video poster row =="
cat > "$WORK/page4.html" <<HTML
<html><head><title>Vid1</title></head>
<body>
<p>vbefore</p>
<video src="file://$WORK/nope-video.mp4" poster="file://$WORK/pix.png"></video>
<p>vafter</p>
</body></html>
HTML
printf 'go:file://%s\n' "$WORK/page4.html" > "$REQ"
ok=0
for _ in $(seq 1 80); do
  if grep -q "^URL|file://$WORK/page4.html$" "$PF" 2>/dev/null      && grep -q "status=Status: ready" "$UI" 2>/dev/null; then ok=1; break; fi
  sleep 0.5
done
if [ "$ok" != "1" ]; then
  fail "VID1 page did not become ready"
else
  grep '^VIDEO|' "$PF" || true
  if grep -q '^VIDEO|.*/#.desktop/nb_sprites/m[0-9][0-9]*|' "$PF" 2>/dev/null; then
    note "PASS: VIDEO row with sprite present"
  else
    fail "no VIDEO sprite row in page.state"
  fi
  if ls "$S"/#.desktop/nb_sprites/m*/sprite.csv >/dev/null 2>&1; then
    note "PASS: video poster sprite.csv exists"
  else
    fail "no sprite.csv for video poster"
  fi
  if grep -q 'c_[0-9]*_kind=video' "$UI" 2>/dev/null; then
    note "PASS: ui projection contains video item"
  else
    fail "ui projection missing video item"
  fi
  if grep -q "c_[0-9]*_action=.*ffplay" "$UI" 2>/dev/null; then
    note "PASS: ui projection wires ffplay action"
  else
    fail "ui projection missing ffplay action"
  fi
fi

# ---- IMG3 srcset/data-src/picture (local) ----------------------------
note "== IMG3 srcset/data-src/picture =="
cat > "$WORK/page5.html" <<HTML
<html><head><title>Img3</title></head>
<body>
<p>s1</p><img srcset="file://$WORK/pix.png 1x, file://$WORK/pix3.png 2x" alt="srcsetimg">
<p>s2</p><img data-src="file://$WORK/pix.png" alt="lazysrc">
<p>s3</p><picture><source srcset="file://$WORK/pix3.png"><img src="file://$WORK/pix.png" alt="pictureimg"></picture>
<p>s4</p>
</body></html>
HTML
printf 'go:file://%s\n' "$WORK/page5.html" > "$REQ"
ok=0
for _ in $(seq 1 80); do
  if grep -q "^URL|file://$WORK/page5.html$" "$PF" 2>/dev/null \
     && grep -q "status=Status: ready" "$UI" 2>/dev/null; then ok=1; break; fi
  sleep 0.5
done
if [ "$ok" != "1" ]; then
  fail "IMG3 page did not become ready"
else
  grep '^IMG|' "$PF" || true
  if grep -q 'srcsetimg' "$PF" 2>/dev/null; then
    note "PASS: srcset image row present"
  else
    fail "srcset image missing"
  fi
  if grep -q 'lazysrc' "$PF" 2>/dev/null; then
    note "PASS: data-src lazy image row present"
  else
    fail "data-src lazy image missing"
  fi
  if grep -q 'pictureimg' "$PF" 2>/dev/null; then
    note "PASS: picture image row present"
  else
    fail "picture image missing"
  fi
  NIMG3=$(grep -c '^IMG|.*/#.desktop/nb_sprites/m[0-9][0-9]*|' "$PF" 2>/dev/null || echo 0)
  if [ "$NIMG3" -ge 3 ]; then
    note "PASS: IMG3 sprite-backed rows ($NIMG3)"
  else
    fail "expected >=3 sprite-backed IMG3 rows, got $NIMG3"
  fi
fi

# ---- IMG4 CSS background-image (local) -------------------------------
note "== IMG4 css background-image =="
cat > "$WORK/page6.html" <<HTML
<html><head><title>Img4</title></head>
<body>
<p>b1</p>
<div style="width:64px;height:64px;background-image:url('file://$WORK/pix.png')">bgdiv</div>
<p>b2</p>
</body></html>
HTML
printf 'go:file://%s\n' "$WORK/page6.html" > "$REQ"
ok=0
for _ in $(seq 1 80); do
  if grep -q "^URL|file://$WORK/page6.html$" "$PF" 2>/dev/null \
     && grep -q "status=Status: ready" "$UI" 2>/dev/null; then ok=1; break; fi
  sleep 0.5
done
if [ "$ok" != "1" ]; then
  fail "IMG4 page did not become ready"
else
  grep '^IMG|' "$PF" || true
  if grep -q '^IMG|.*/#.desktop/nb_sprites/m[0-9][0-9]*|' "$PF" 2>/dev/null; then
    note "PASS: css background-image produced sprite IMG row"
  else
    fail "css background-image missing sprite IMG row"
  fi
fi

# ---- IMG5 stylesheet background-image (local) -------------------------
note "== IMG5 stylesheet background-image =="
cat > "$WORK/page7.html" <<HTML
<html><head><title>Img5</title>
<style>.hero{background-image:url('file://$WORK/pix.png');width:64px;height:64px}</style>
</head><body><div class="hero">hero</div></body></html>
HTML
printf 'go:file://%s\n' "$WORK/page7.html" > "$REQ"
ok=0
for _ in $(seq 1 80); do
  if grep -q "^URL|file://$WORK/page7.html$" "$PF" 2>/dev/null \
     && grep -q "status=Status: ready" "$UI" 2>/dev/null; then ok=1; break; fi
  sleep 0.5
done
if [ "$ok" != "1" ]; then
  fail "IMG5 page did not become ready"
else
  grep '^IMG|' "$PF" || true
  if grep -q '^IMG|.*/#.desktop/nb_sprites/m[0-9][0-9]*|' "$PF" 2>/dev/null; then
    note "PASS: stylesheet background-image produced sprite IMG row"
  else
    fail "stylesheet background-image missing sprite IMG row"
  fi
fi

# ---- VID2 lazy source/data-src (local) -------------------------------
note "== VID2 lazy video source =="
cat > "$WORK/page8.html" <<HTML
<html><head><title>Vid2</title></head>
<body>
<video poster="file://$WORK/pix.png"><source data-src="file://$WORK/nope2.mp4"></video>
</body></html>
HTML
printf 'go:file://%s\n' "$WORK/page8.html" > "$REQ"
ok=0
for _ in $(seq 1 80); do
  if grep -q "^URL|file://$WORK/page8.html$" "$PF" 2>/dev/null \
     && grep -q "status=Status: ready" "$UI" 2>/dev/null; then ok=1; break; fi
  sleep 0.5
done
if [ "$ok" != "1" ]; then
  fail "VID2 page did not become ready"
else
  grep '^VIDEO|' "$PF" || true
  if grep -q '^VIDEO|.*/#.desktop/nb_sprites/m[0-9][0-9]*|.*nope2.mp4|video' "$PF" 2>/dev/null; then
    note "PASS: lazy video source produced VIDEO row"
  else
    fail "lazy video source missing VIDEO row/action URL"
  fi
fi

# ---- VID3 lazy poster/data-poster (local) ----------------------------
note "== VID3 lazy poster =="
cat > "$WORK/page9.html" <<HTML
<html><head><title>Vid3</title></head>
<body>
<video data-poster="file://$WORK/pix.png" src="file://$WORK/nope3.mp4"></video>
</body></html>
HTML
printf 'go:file://%s\n' "$WORK/page9.html" > "$REQ"
ok=0
for _ in $(seq 1 80); do
  if grep -q "^URL|file://$WORK/page9.html$" "$PF" 2>/dev/null \
     && grep -q "status=Status: ready" "$UI" 2>/dev/null; then ok=1; break; fi
  sleep 0.5
done
if [ "$ok" != "1" ]; then
  fail "VID3 page did not become ready"
else
  grep '^VIDEO|' "$PF" || true
  if grep -q '^VIDEO|.*/#.desktop/nb_sprites/m[0-9][0-9]*|' "$PF" 2>/dev/null; then
    note "PASS: lazy poster video produced sprite VIDEO row"
  else
    fail "lazy poster video missing sprite VIDEO row"
  fi
fi

# ---- IMG6 external stylesheet background-image (local) ----------------
note "== IMG6 external stylesheet background-image =="
cat > "$WORK/style6.css" <<CSS
.hero2{background-image:url('pix.png');width:64px;height:64px}
CSS
cat > "$WORK/page10.html" <<HTML
<html><head><title>Img6</title>
<link rel="stylesheet" href="file://$WORK/style6.css">
</head><body><div class="hero2">hero2</div></body></html>
HTML
printf 'go:file://%s\n' "$WORK/page10.html" > "$REQ"
ok=0
for _ in $(seq 1 80); do
  if grep -q "^URL|file://$WORK/page10.html$" "$PF" 2>/dev/null \
     && grep -q "status=Status: ready" "$UI" 2>/dev/null; then ok=1; break; fi
  sleep 0.5
done
if [ "$ok" != "1" ]; then
  fail "IMG6 page did not become ready"
else
  grep '^IMG|' "$PF" || true
  if grep -q '^IMG|.*/#.desktop/nb_sprites/m[0-9][0-9]*|' "$PF" 2>/dev/null; then
    note "PASS: external stylesheet background-image produced sprite IMG row"
  else
    fail "external stylesheet background-image missing sprite IMG row"
  fi
  # http-linked stylesheet variant (reuses local server)
  if [ -n "${PORT:-}" ]; then
    cat > "$WORK/style6b.css" <<CSS
.hero2b{background-image:url('/pix2.png');width:64px;height:64px}
CSS
    cat > "$WORK/page10b.html" <<HTML
<html><head><title>Img6b</title>
<link rel="stylesheet" href="http://127.0.0.1:${PORT}/style6b.css">
</head><body><div class="hero2b">hero2b</div></body></html>
HTML
    printf 'go:http://127.0.0.1:%s/page10b.html\n' "$PORT" > "$REQ"
    ok2=0
    for _ in $(seq 1 80); do
      if grep -q "^URL|http://127.0.0.1:${PORT}/page10b.html$" "$PF" 2>/dev/null && grep -q "status=Status: ready" "$UI" 2>/dev/null; then ok2=1; break; fi
      sleep 0.5
    done
    if [ "$ok2" = "1" ] && grep -q '^IMG|.*/#.desktop/nb_sprites/m[0-9][0-9]*|' "$PF" 2>/dev/null; then
      note "PASS: http-linked stylesheet background-image produced sprite IMG row"
    else
      fail "http-linked stylesheet background-image missing sprite IMG row"
    fi
  fi
fi

if [ "$FAIL" -eq 0 ]; then
  echo "nb_img_local_test.sh PASS"
  exit 0
else
  echo "--- status ---"; tail -20 "$UI" 2>/dev/null || true
  echo "--- state ---"; tail -60 "$PF" 2>/dev/null || true
  echo "--- mgr ---"; tail -40 /tmp/nb_img_local_manager.out 2>/dev/null || true
  echo "nb_img_local_test.sh FAIL"
  exit 1
fi
