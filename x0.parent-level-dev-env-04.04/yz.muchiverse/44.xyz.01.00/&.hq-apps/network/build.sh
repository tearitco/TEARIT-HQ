#!/bin/bash
# build.sh - builds the network cell's real apps.
#   network_browser_manager.+x  - real manager (fetch + simple HTML
#     extraction), publishes #.desktop/network_browser_*.state.txt.
#     Shared by BOTH the real, current window (button.sh -> shared
#     khtpm_core_render.+x's generic default path, <module>-launches
#     this same binary) and network_browser_render_ascii.c's own CLI
#     mirror (khtpm-hq-app-cli.sh) - this file has zero Elem/X11
#     dependency, doesn't need any of the shared khtpm_*.c copies.
#
# REAL FIX 2026-09-01 - cli_io_window.c, network_browser_render.c, and
# network_browser_render_ascii.c's own X11 sibling were the OLD, now-
# retired standalone renderer stack (direct live report: "so ur telling
# me we havent wired up the real browser to toolbar yet? ... clean up
# the old one. delete it. its in a git branch anyways") - deleted, not
# built here anymore. See git history (branch consolidate-taskbar-
# strip and earlier) if any of them are ever needed again.
# Binaries live in +x/ (git-ignored).
set -u
SDIR="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$SDIR/+x" "$SDIR/ops/+x"
CC=${CC:-gcc}
JSDIR="$SDIR/../js"


# 2026-11-23: wasm3 (MIT, v0.5.0, pinned in third_party/wasm3/PINNED.txt) is vendored as
# source/ + LICENSE; libwasm3.a is built here (gitignored). Without it the worker could
# not be rebuilt (audit P1-5). Excluded: wasi/uvwasi/meta_wasi/tracer (not used by nb_host.h).
W3="$SDIR/../../../third_party/wasm3/source"
if [ ! -f "$W3/m3_env.c" ]; then echo "ERROR: $W3 missing (vendored wasm3, see third_party/wasm3/PINNED.txt)"; exit 1; fi
if [ ! -f "$W3/libwasm3.a" ]; then
  echo "-- libwasm3.a"
  W3O="$(mktemp -d)"
  for f in m3_api_libc m3_bind m3_code m3_compile m3_core m3_deterministic m3_env m3_exec m3_function m3_info m3_module m3_parse m3_snapshot m3_validate m3_xxh64; do
    $CC -std=gnu11 -O2 -w -I"$W3" -c "$W3/$f.c" -o "$W3O/$f.o" || exit 1
  done
  ar rcs "$W3/libwasm3.a" "$W3O"/*.o && rm -rf "$W3O" && echo "OK libwasm3.a" || exit 1
fi
echo "-- network_browser_manager -> +x/network_browser_manager.+x"
$CC -std=c11 -Wall -O2 -o "$SDIR/+x/network_browser_manager.+x" "$SDIR/network_browser_manager.c" "$SDIR/nb_dom.c" && echo "OK network_browser_manager" || exit 1

# 2026-09-02 (merge-test pass): the two new ops the manager shells out
# to for JS eval and media->sprite conversion. QuickJS (2026-06-04) is a
# real, vendored (not git-submoduled) third-party multi-TU engine —
# quickjs.c + cutils.c + libregexp.c + libunicode.c + dtoa.c — same
# convention as stb_image.h already used elsewhere in the house - both
# live in the shared &.hq-apps/js/ dir, not copied per-op.
echo "-- nb_request_op -> ops/+x/nb_request_op.+x"
$CC -std=c11 -Wall -O2 -o "$SDIR/ops/+x/nb_request_op.+x" "$SDIR/ops/nb_request_op.c" && echo "OK nb_request_op" || exit 1

echo "-- nb_js_eval -> ops/+x/nb_js_eval.+x"
ICU_CFLAGS=""
ICU_LIBS=""
if pkg-config --exists icu-i18n 2>/dev/null; then
  ICU_CFLAGS="$(pkg-config --cflags icu-i18n)"
  ICU_LIBS="$(pkg-config --libs icu-i18n)"
fi
$CC -std=gnu11 -Wall -O2 -D_GNU_SOURCE -DCONFIG_VERSION=\"2026-06-04\" -DNDEBUG -fwrapv -pthread -I"$JSDIR" -I"$SDIR/../../../third_party/wasm3/source" $ICU_CFLAGS -o "$SDIR/ops/+x/nb_js_eval.+x" "$SDIR/ops/nb_js_eval.c" "$JSDIR/quickjs.c" "$JSDIR/cutils.c" "$JSDIR/libregexp.c" "$JSDIR/libunicode.c" "$JSDIR/dtoa.c" "$SDIR/../../../third_party/wasm3/source/libwasm3.a" -lm -lcrypto $ICU_LIBS && echo "OK nb_js_eval" || exit 1

# 2026-09-04 (NB-JS worker plan step 2): resident worker owned by the
# manager, line-RPC over a socketpair dup2'd to stdin/stdout. Shares the
# rung-1/6 host via ops/nb_host.h with the one-shot nb_js_eval above.
# Step 3 adds nb_dom.c (the manager's DOM serializer) so the worker can
# rebuild the fetch.dom tree in its own heap.
echo "-- nb_js_worker -> ops/+x/nb_js_worker.+x"
# WebGL (2026-10-07): EGL+GLES2 when present (getContext('webgl') is real);
# without the headers it builds anyway and webgl reads undefined.
# NOTE: libs go after the sources (link order matters with --as-needed).
GL_CFLAGS=""
GL_LIBS=""
if pkg-config --exists egl glesv2 2>/dev/null; then
  GL_CFLAGS="-DNB_HAVE_GLES $(pkg-config --cflags egl glesv2)"
  GL_LIBS="$(pkg-config --libs egl glesv2)"
else
  echo "note: no egl/glesv2 dev - worker builds without WebGL"
fi
ICU_CFLAGS=""
ICU_LIBS=""
if pkg-config --exists icu-i18n 2>/dev/null; then
  ICU_CFLAGS="$(pkg-config --cflags icu-i18n)"
  ICU_LIBS="$(pkg-config --libs icu-i18n)"
fi
# -rdynamic: NB_CRASH_BT backtraces resolve function names instead of bare
# addresses (backtrace_symbols_fd uses the dynamic symbol table).
$CC -std=gnu11 -Wall -O2 -D_GNU_SOURCE -DCONFIG_VERSION=\"2026-06-04\" -DNDEBUG -fwrapv -pthread -rdynamic -I"$JSDIR" -I"$SDIR/../../../third_party/wasm3/source" $GL_CFLAGS $ICU_CFLAGS -o "$SDIR/ops/+x/nb_js_worker.+x" "$SDIR/ops/nb_js_worker.c" "$SDIR/nb_dom.c" "$SDIR/nb_css.c" "$JSDIR/quickjs.c" "$JSDIR/cutils.c" "$JSDIR/libregexp.c" "$JSDIR/libunicode.c" "$JSDIR/dtoa.c" "$SDIR/../../../third_party/wasm3/source/libwasm3.a" -lm -lcrypto -lssl -lcrypto $GL_LIBS $ICU_LIBS && echo "OK nb_js_worker" || exit 1

# 2026-12-02: V8 (Node) side-by-side worker launcher for CF/engine A/B.
# Same framed NB protocol as nb_js_worker.+x; script selected by NB_V8_WORKER_SCRIPT.
echo "-- nb_js_worker_v8 -> ops/+x/nb_js_worker_v8.+x"
$CC -std=gnu11 -Wall -O2 -D_GNU_SOURCE -o "$SDIR/ops/+x/nb_js_worker_v8.+x" "$SDIR/ops/nb_js_worker_v8.c" && echo "OK nb_js_worker_v8" || exit 1

# 2026-12-03: real-browser (Chromium/puppeteer) NB worker launcher for CF A/B.
# Same framed NB protocol; script selected by NB_CHROME_WORKER_SCRIPT.
echo "-- nb_js_worker_chrome -> ops/+x/nb_js_worker_chrome.+x"
$CC -std=gnu11 -Wall -O2 -D_GNU_SOURCE -o "$SDIR/ops/+x/nb_js_worker_chrome.+x" "$SDIR/ops/nb_js_worker_chrome.c" && echo "OK nb_js_worker_chrome" || exit 1

# 2026-11-08: C port of tests/nb_probe.py (hermetic page probe over the worker framed RPC; the five nb_*_test.sh use it). Replaces the Python harness.
echo "-- nb_probe -> ops/+x/nb_probe.+x"
$CC -std=gnu11 -Wall -O2 -o "$SDIR/ops/+x/nb_probe.+x" "$SDIR/ops/nb_probe.c" && echo "OK nb_probe" || exit 1

echo "-- nb_media_to_sprite -> ops/+x/nb_media_to_sprite.+x"
$CC -std=c11 -Wall -O2 -I"$JSDIR" -o "$SDIR/ops/+x/nb_media_to_sprite.+x" "$SDIR/ops/nb_media_to_sprite.c" -lm && echo "OK nb_media_to_sprite" || exit 1

# 2026-09-11 (task C, video-in-canvas V2): vendored wraith-alpha player
# (ops/nb_video_player.c, same contract as chtmgl-video-isolate's) + the
# resident 8fps frame->sprite pump (ops/nb_video_pump.c). Player forks its
# own child loop; the manager owns both, pump exits on control=stop or
# natural end.
echo "-- nb_video_player -> ops/+x/nb_video_player.+x"
$CC -std=c11 -Wall -O2 -o "$SDIR/ops/+x/nb_video_player.+x" "$SDIR/ops/nb_video_player.c" && echo "OK nb_video_player" || exit 1

echo "-- nb_video_pump -> ops/+x/nb_video_pump.+x"
$CC -std=c11 -Wall -O2 -o "$SDIR/ops/+x/nb_video_pump.+x" "$SDIR/ops/nb_video_pump.c" && echo "OK nb_video_pump" || exit 1

# 2026-09-12 (task C V3, full-fps video): real-time libav decode + ALSA
# out op that publishes canvas raw+receipt directly (no pump). Needs
# libav* + alsa dev (pkg-config); skipped cleanly when absent so the
# manager falls back to the V2 pump path.
echo "-- nb_video_play -> ops/+x/nb_video_play.+x"
if pkg-config --exists libavformat libavcodec libavutil libswscale libswresample alsa; then
  $CC -std=c11 -Wall -Wextra -O2 -o "$SDIR/ops/+x/nb_video_play.+x" "$SDIR/ops/nb_video_play.c" $(pkg-config --cflags --libs libavformat libavcodec libavutil libswscale libswresample alsa) && echo "OK nb_video_play" || exit 1
else
  echo "skip nb_video_play (no libav/alsa dev)"
fi

# 2026-09-14 (task C V4, pure-C YouTube resolver): yt_resolve replaces
# the popen'd ~/.local/bin/yt-dlp --get-url call inside nb_video_play.
# Posts innerTube youtubei/v1/player with the ANDROID client context
# (which mints direct googlevideo URLs, no signature deciphering),
# parses streamingData, prints best mp4 stream URL. Deps: system curl.
echo "-- yt_resolve -> ops/+x/yt_resolve.+x"
$CC -std=c11 -Wall -Wextra -O2 -o "$SDIR/ops/+x/yt_resolve.+x" "$SDIR/ops/yt_resolve.c" && echo "OK yt_resolve" || exit 1
