#!/bin/sh
# chim_chat_op fixture run (scratch only; lead judges).
#   sh run.txt        (from anywhere; paths are relative to this file)
# Binary: $CHIM_CHAT_OP or ../chim_chat_op next to fix/.
# Pet-trainer data: $PET_TRAINER_DIR or the live house copy below.
# Scenarios: main (a)(b)(d)(e)(f)(g) staged ticks, flood (b)(c),
# needs (d) rising-edge-once, voiceoff (h), longname speaker>30 refuse.
set -u
B=$(cd "$(dirname "$0")" && pwd)
OP=${CHIM_CHAT_OP:-$B/../chim_chat_op}
SRC=$B/../src
PET=${PET_TRAINER_DIR:-/home/debil/Desktop/github/TEARIT-HQ/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00/@.apps/pet-trainer}
FAIL=0
note() { echo "== $*"; }
bad() { echo "FAIL: $*"; FAIL=1; }
has() { # has <file> <literal>
  if grep -Fq -- "$2" "$1"; then echo "ok: $1 has $2"; else bad "$1 missing: $2"; fi
}
case_op() { # case_op <scenario-dir> <extra editor flag0|-> <tick|status>
  $OP "$B/rules.pdl" "$1/ledger.pdl" "$1/chat.txt" "$1/pref.pdl" "$1/audio" \
      "$B/@.apps/chimochio/voices.pdl" "$1/editor" "$2"
}

note "setup scratch layout (script derivation: voices.pdl dir + ../pet-trainer/ops/pet_tts_local.py)"
rm -rf "$B/main" "$B/flood" "$B/needs" "$B/voiceoff" "$B/longname"
mkdir -p "$B/@.apps/chimochio" "$B/@.apps/pet-trainer/ops"
for s in main flood needs voiceoff longname; do mkdir -p "$B/$s/audio" "$B/$s/editor"; touch "$B/$s/chat.txt"; done
cp "$SRC/voices.pdl" "$B/@.apps/chimochio/voices.pdl"
cp "$SRC/rules_add.pdl" "$B/rules.pdl"
cp "$PET/voices.pdl" "$B/@.apps/pet-trainer/voices.pdl"
ln -sf "$PET/ops/pet_tts_local.py" "$B/@.apps/pet-trainer/ops/pet_tts_local.py"
printf '0\n' > "$B/flood/editor/flag_voice.txt"
printf '0\n' > "$B/needs/editor/flag_voice.txt"
printf '0\n' > "$B/voiceoff/editor/flag_voice.txt"
printf '0\n' > "$B/longname/editor/flag_voice.txt"

note "main stage1: flood of 5 events + 5 own-seat TURNs (a) <=1/turn"
cat > "$B/main/ledger.pdl" <<'EOF'
SEAT | P1 | NW | human | AliceSeat
SEAT | P2 | SE | human | BobSeat
SPAWN | hero | P1 | People1 | 0 | 1 | 1
SPAWN | foe | P2 | Monster | 0 | 2 | 1
SPAWN | farmer | P1 | People3 | 0 | 3 | 3
CAPTURE | hero | takes | foe | 2,1
SKILL | hero | bolt | target | 2,1 | mp_after | 2 | cd_until | 1
OFFER | t1 | from P1 | gives | item:wheat:1 | wants | pts:gold:5
ACCEPT | t1 | P2
TRADE | t1 | P1 | P2 | gave item:wheat:1 got pts:gold:5 | fee | 0
FARM | farmer | 3,3 | wheat | plant_turn | 0
TURN | 1 | P1
TURN | 2 | P1
TURN | 3 | P1
TURN | 4 | P1
TURN | 5 | P1
EOF
case_op "$B/main" tick > "$B/main/out1.txt" || bad "main tick1 rc"
cat "$B/main/out1.txt"
has "$B/main/out1.txt" "SAID|hero|foe is mine - taken!"
has "$B/main/out1.txt" "SAID|foe|Down... hero got me."
has "$B/main/out1.txt" "SAID|AliceSeat|Trade t1 done: P1 -> P2."
has "$B/main/out1.txt" "SAID|AliceSeat|I offer t1: my item:wheat:1, for pts:gold:5."
has "$B/main/out1.txt" "SAID|hero|I am starving."
has "$B/main/out1.txt" "HELD|7"
has "$B/main/out1.txt" "DROPPED|2"
[ "$(grep -c '^SAID|' "$B/main/out1.txt")" = 5 ] || bad "main tick1 SAID count != 5 turns"

note "main tick1b: no new rows -> no SAID, chat unchanged (b)"
cp "$B/main/chat.txt" "$B/main/chat.bak"
case_op "$B/main" tick > "$B/main/out1b.txt" || bad "main tick1b rc"
if grep -q '^SAID|' "$B/main/out1b.txt"; then bad "tick1b emitted with no TURN"; fi
cmp -s "$B/main/chat.txt" "$B/main/chat.bak" || bad "tick1b changed chat.txt"
has "$B/main/out1b.txt" "HELD|7"

note "main status: prints cursor/queue/bands, writes nothing"
md5sum "$B/main/pref.pdl" | awk '{print $1}' > "$B/main/md5.before"
case_op "$B/main" status > "$B/main/status.txt" || bad "status rc"
cat "$B/main/status.txt"
has "$B/main/status.txt" "QUEUE|7"
has "$B/main/status.txt" "BAND|hero|hunger=5|thirst=5|hband=2|tband=2"
md5sum "$B/main/pref.pdl" | awk '{print $1}' > "$B/main/md5.after"
cmp -s "$B/main/md5.before" "$B/main/md5.after" || bad "status rewrote pref"

note "main stage2: HARVEST + EAT(rearm) + 3 TURNs"
cat >> "$B/main/ledger.pdl" <<'EOF'
HARVEST | farmer | 3,3 | wheat | 1
EAT | hero | wheat
TURN | 6 | P1
TURN | 7 | P1
TURN | 8 | P1
EOF
case_op "$B/main" tick > "$B/main/out2.txt" || bad "main tick2 rc"
cat "$B/main/out2.txt"
has "$B/main/out2.txt" "SAID|hero|I am parched."
has "$B/main/out2.txt" "SAID|farmer|I am starving."

note "main stage3: 10 TURNs drain queue; crop-ready once (e), needs once per run (d)"
cat >> "$B/main/ledger.pdl" <<'EOF'
TURN | 9 | P1
TURN | 10 | P1
TURN | 11 | P1
TURN | 12 | P1
TURN | 13 | P1
TURN | 14 | P1
TURN | 15 | P1
TURN | 16 | P1
TURN | 17 | P1
TURN | 18 | P1
EOF
case_op "$B/main" tick > "$B/main/out3.txt" || bad "main tick3 rc"
cat "$B/main/out3.txt"
has "$B/main/out3.txt" "SAID|farmer|My wheat is ready at 3,3."
case_op "$B/main" tick > "$B/main/out4.txt" || bad "main tick4 rc"
if [ -s "$B/main/out4.txt" ]; then bad "tick4 (no new rows) not silent: $(cat "$B/main/out4.txt")"; fi

note "main (f): chat.txt byte-exact"
cat > "$B/main/expected.txt" <<'EOF'
hero: foe is mine - taken!
foe: Down... hero got me.
AliceSeat: Trade t1 done: P1 -> P2.
AliceSeat: I offer t1: my item:wheat:1, for pts:gold:5.
hero: I am starving.
hero: I am parched.
farmer: I am starving.
farmer: I am parched.
farmer: My wheat is ready at 3,3.
hero: I am starving.
farmer: Harvested wheatx1.
hero: I could drink.
farmer: I could eat.
farmer: I could drink.
hero: I could eat.
EOF
if cmp -s "$B/main/chat.txt" "$B/main/expected.txt"; then echo "ok: chat.txt byte-exact"; else
  bad "chat.txt differs"; diff "$B/main/expected.txt" "$B/main/chat.txt" || true
fi
[ "$(grep -c '^farmer: My wheat is ready' "$B/main/chat.txt")" = 1 ] || bad "crop_ready not exactly once"
[ "$(grep -c '^farmer: I am starving\.$' "$B/main/chat.txt")" = 1 ] || bad "farmer starving not exactly once"

note "main (g): voice wav from real pet_tts_local.py via derived path (poll up to 60s)"
WAV="$B/main/audio/say_chim-People1_4a5dc765.wav"
i=0
while [ ! -f "$WAV" ] && [ $i -lt 30 ]; do sleep 2; i=$((i+1)); done
if [ -f "$WAV" ]; then
  echo "ok: $WAV exists"
  file "$WAV" 2>/dev/null || true
else
  bad "no wav say_chim-People1_4a5dc765.wav (djb of 'foe is mine - taken!') after poll"; ls -la "$B/main/audio"
fi

note "flood (c): 10 SKILLs, cap 8 -> 2 dropped, 1 emitted per TURN"
cat > "$B/flood/ledger.pdl" <<'EOF'
SEAT | P1 | NW | human | SoloSeat
SPAWN | solo | P1 | People1 | 0 | 1 | 1
SKILL | solo | bolt | target | 1,1 | mp_after | 0 | cd_until | 1
SKILL | solo | bolt | target | 1,1 | mp_after | 0 | cd_until | 1
SKILL | solo | bolt | target | 1,1 | mp_after | 0 | cd_until | 1
SKILL | solo | bolt | target | 1,1 | mp_after | 0 | cd_until | 1
SKILL | solo | bolt | target | 1,1 | mp_after | 0 | cd_until | 1
SKILL | solo | bolt | target | 1,1 | mp_after | 0 | cd_until | 1
SKILL | solo | bolt | target | 1,1 | mp_after | 0 | cd_until | 1
SKILL | solo | bolt | target | 1,1 | mp_after | 0 | cd_until | 1
SKILL | solo | bolt | target | 1,1 | mp_after | 0 | cd_until | 1
SKILL | solo | bolt | target | 1,1 | mp_after | 0 | cd_until | 1
TURN | 1 | P1
EOF
case_op "$B/flood" tick > "$B/flood/out.txt" || bad "flood tick rc"
cat "$B/flood/out.txt"
has "$B/flood/out.txt" "SAID|solo|bolt!"
has "$B/flood/out.txt" "HELD|7"
has "$B/flood/out.txt" "DROPPED|2"
case_op "$B/flood" tick > "$B/flood/out2.txt" || bad "flood tick2 rc"
if grep -q '^SAID|' "$B/flood/out2.txt"; then bad "flood tick2 emitted without TURN"; fi

note "needs (d): hungry once at line 3, starving once at line 5, then silent"
cat > "$B/needs/ledger.pdl" <<'EOF'
SEAT | P1 | NW | human | NibSeat
SPAWN | nib | P1 | People1 | 0 | 1 | 1
TURN | 1 | P1
TURN | 2 | P1
TURN | 3 | P1
TURN | 4 | P1
TURN | 5 | P1
TURN | 6 | P1
TURN | 7 | P1
TURN | 8 | P1
EOF
case_op "$B/needs" tick > "$B/needs/out.txt" || bad "needs tick rc"
cat "$B/needs/out.txt" "$B/needs/chat.txt"
printf 'nib: I could eat.\nnib: I could drink.\nnib: I am starving.\nnib: I am parched.\n' > "$B/needs/expected.txt"
if cmp -s "$B/needs/chat.txt" "$B/needs/expected.txt"; then echo "ok: needs chat exact (edges once)"; else
  bad "needs chat differs"; diff "$B/needs/expected.txt" "$B/needs/chat.txt" || true
fi

note "voiceoff (h): flag_voice.txt=0 -> text yes, no wav"
cat > "$B/voiceoff/ledger.pdl" <<'EOF'
SEAT | P1 | NW | human | VSeat
SEAT | P2 | SE | human | WSeat
SPAWN | vi | P1 | Actor3 | 0 | 1 | 1
SPAWN | victim | P2 | Evil | 0 | 2 | 1
CAPTURE | vi | takes | victim | 2,1
TURN | 1 | P1
EOF
case_op "$B/voiceoff" tick > "$B/voiceoff/out.txt" || bad "voiceoff tick rc"
cat "$B/voiceoff/out.txt"
has "$B/voiceoff/chat.txt" "vi: victim is mine - taken!"
if ls "$B/voiceoff/audio"/say_chim-*.wav >/dev/null 2>&1; then bad "voiceoff produced a wav"; else echo "ok: no wav with flag_voice=0"; fi

note "longname: 31-char speaker refused-that-line, captured line still said"
LONG=$(printf 'a%.0s' $(seq 1 31))
{
  echo "SEAT | P1 | NW | human | LSeat"
  echo "SEAT | P2 | SE | human | MSeat"
  echo "SPAWN | $LONG | P1 | People2 | 0 | 1 | 1"
  echo "SPAWN | prey | P2 | Evil | 0 | 2 | 1"
  echo "CAPTURE | $LONG | takes | prey | 2,1"
  echo "TURN | 1 | P1"
} > "$B/longname/ledger.pdl"
case_op "$B/longname" tick > "$B/longname/out.txt" || bad "longname tick rc"
cat "$B/longname/out.txt"
has "$B/longname/out.txt" "SAID|prey|Down... ${LONG} got me."
has "$B/longname/out.txt" "DROPPED|1"
if grep -Fq "${LONG}: " "$B/longname/chat.txt"; then bad "31-char speaker reached chat.txt"; else echo "ok: long speaker absent from chat.txt"; fi

note "usage/refuse checks"
$OP 2>/dev/null; [ $? = 2 ] || bad "no-arg usage rc != 2"
$OP "$B/rules.pdl" "$B/main/ledger.pdl" "$B/main/chat.txt" "$B/main/pref.pdl" "$B/main/audio" "$B/@.apps/chimochio/voices.pdl" "$B/main/editor" bogus 2>/dev/null
[ $? = 2 ] || bad "bad verb rc != 2"
printf 'CURSOR|999999\n' > "$B/main/badpref.pdl"
$OP "$B/rules.pdl" "$B/main/ledger.pdl" "$B/main/chat.txt" "$B/main/badpref.pdl" "$B/main/audio" "$B/@.apps/chimochio/voices.pdl" "$B/main/editor" tick > "$B/main/refuse.txt" 2>&1
rc=$?; cat "$B/main/refuse.txt"
[ $rc = 3 ] || bad "cursor-past-EOF rc != 3 (got $rc)"
has "$B/main/refuse.txt" "REFUSE | CURSOR"

if [ $FAIL = 0 ]; then echo "ALL PASS"; else echo "FAILURES ABOVE"; exit 1; fi
