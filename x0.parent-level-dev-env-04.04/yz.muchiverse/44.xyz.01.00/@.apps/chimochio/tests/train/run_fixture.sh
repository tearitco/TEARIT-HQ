#!/bin/bash
# chim_train_op fixture run (scratch only, 2026-12-15)
S=/tmp/opencode/chim-build43
HA=/home/debil/Desktop/github/TEARIT-HQ/x0.parent-level-dev-env-04.04/yz.muchiverse/44.xyz.01.00
APP="$HA/@.apps/chimochio"
B=$S/bin; A=$S/appdir; M=$S/mapdir; L=$S/train.pdl
FAILS=0; PASSN=0
note(){ echo "== $*"; }
ok(){ PASSN=$((PASSN+1)); echo "[PASS] $*"; }
bad(){ FAILS=$((FAILS+1)); echo "[FAIL] $*"; }
# run_cmd <label> <expected_exit> <outfile> -- cmd...
run_cmd(){
  local label=$1 want=$2 out=$3; shift 3
  echo "+ $*"
  "$@" >"$out" 2>"$out.err"; local rc=$?
  cat "$out"; [ -s "$out.err" ] && sed 's/^/stderr: /' "$out.err"
  echo "exit=$rc (want $want)"
  if [ "$rc" = "$want" ]; then ok "$label exit"; else bad "$label exit got $rc want $want"; fi
  return $rc
}
has(){ if grep -qF -- "$2" "$1"; then ok "$3"; else bad "$3 (missing '$2' in $1)"; fi }
hasnot(){ if grep -qF -- "$2" "$1"; then bad "$3 (unexpected '$2' in $1)"; else ok "$3"; fi }
sha(){ sha256sum "$L" | awk '{print $1}'; }
sha_same(){ if [ "$(sha)" = "$2" ]; then ok "$1 (ledger unchanged)"; else bad "$1 (ledger CHANGED)"; fi }

note "build scratch siblings from live sources"
mkdir -p "$B" "$A/data" "$M"
cp "$APP/rules.pdl" "$A/rules.pdl"; cp "$APP/data/classes.pdl" "$A/data/classes.pdl"
cp "$APP/modes.pdl" "$A/modes.pdl" 2>/dev/null || true
for spec in \
  "chim_train_op $S/chim_train_op.c" \
  "chim_play_op $APP/ops/chim_play_op.c" \
  "chim_xp_op $APP/ops/chim_xp_op.c" \
  "chim_skill_op $APP/ops/chim_skill_op.c" \
  "chim_capture_op $APP/ops/chim_capture_op.c" \
  "chim_capture2_op $APP/ops/chim_capture2_op.c" \
  "chim_unit_at_op $APP/ops/chim_unit_at_op.c"; do
  set -- $spec; name=$1; src=$2
  echo "gcc -std=c11 -Wall -Wextra -O2 -o $B/$name.+x $src"
  gcc -std=c11 -Wall -Wextra -O2 -o "$B/$name.+x" "$src" -lm >"$S/build_$name.log" 2>&1
  rc=$?; echo "exit=$rc"; cat "$S/build_$name.log"
  [ $rc = 0 ] && ok "gcc $name" || bad "gcc $name"
done
echo "live play_op pre-existing -Wformat-truncation warnings (2, site: its verb_start unit_id snprintf) are in build_chim_play_op.log; chim_train_op build log bytes: $(wc -c < "$S/build_chim_train_op.log")"
wc -l "$S/chim_train_op.c"

T=$B/chim_train_op.+x; X=$B/chim_xp_op.+x
rm -f "$L" "$L".tmp*

note "(1) init trainee Actor1@(18,22) vs dummy People2@(19,22)"
run_cmd init 0 $S/o_init.txt $T "$A" "$M" "$L" init trainee Actor1 0 18 22 People2 19 22
has $S/o_init.txt "INIT | $L | trainee vs dummy" "init print"
cat "$L"
has "$L" '# train ledger (dojo authority, not a game ledger)' "init header comment"
has "$L" 'SEAT | P1 | NW | human | P1' "init SEAT P1 human"
has "$L" 'SEAT | P2 | SE | ai | P2' "init SEAT P2 ai (dummy seat)"
has "$L" 'SPAWN | trainee | P1 | Actor1 | 0 | 18 | 22' "init SPAWN trainee"
has "$L" 'SPAWN | dummy | P2 | People2 | 0 | 19 | 22' "init SPAWN dummy char0"
grep -q '^TURN | 1 | P1 | ' "$L" && ok "init TURN 1 P1" || bad "init TURN"

note "(2) init again -> EXISTS refusal, ledger unchanged"
before=$(sha); run_cmd init-exists 3 $S/o_exists.txt $T "$A" "$M" "$L" init trainee Actor1 0 18 22 People2 19 22
has $S/o_exists.txt 'REFUSE | EXISTS' "EXISTS relayed"; sha_same "EXISTS" "$before"

note "(3) drill-skill bolt @(19,22) -> play SKILL+EFFECT+XP(skill) on train ledger, then TRAIN row"
run_cmd drill-skill1 0 $S/o_s1.txt $T "$A" "$M" "$L" drill-skill trainee bolt 19 22
has $S/o_s1.txt 'SKILLED | trainee casts bolt on dummy' "play skill relayed"
has $S/o_s1.txt 'XPAWARD | trainee | +5 xp (skill)' "play xp_award on train ledger (xp_skill=5)"
has $S/o_s1.txt 'DRILLED | trainee skill:bolt' "DRILLED print"
has "$L" 'TRAIN | trainee | skill:bolt | turn | 1' "TRAIN row skill turn=1"
has "$L" 'XP | trainee | 5 | skill' "train XP row"

note "(4) drill-skill bolt again immediately -> COOLDOWN refusal (cd=2 until turn 3), nothing appended"
before=$(sha); run_cmd drill-skill2 3 $S/o_s2.txt $T "$A" "$M" "$L" drill-skill trainee bolt 19 22
has $S/o_s2.txt 'REFUSE | COOLDOWN' "COOLDOWN relayed"; sha_same "COOLDOWN" "$before"

note "(5) drill-pass cycle: P1 -> P2 (dummy turn, dummy never acts) -> drill refuses NOTURN -> P1"
run_cmd pass1 0 $S/o_p1.txt $T "$A" "$M" "$L" drill-pass
has $S/o_p1.txt 'TURN | 2 | P2' "pass to dummy seat"
before=$(sha); run_cmd skill-on-dummy-turn 3 $S/o_s3.txt $T "$A" "$M" "$L" drill-skill trainee bolt 19 22
has $S/o_s3.txt 'REFUSE | NOTURN' "NOTURN at P2 turn (drill rhythm)"; sha_same "NOTURN" "$before"
run_cmd pass2 0 $S/o_p2.txt $T "$A" "$M" "$L" drill-pass
has $S/o_p2.txt 'TURN | 3 | P1' "pass back to P1"

note "(6) status mid-way: xp=5 drills=1"
run_cmd status1 0 $S/o_st1.txt $T "$A" "$M" "$L" status trainee
has $S/o_st1.txt 'XP | trainee | xp=5 | lv=1' "status xp relay"
has $S/o_st1.txt 'TRAINED | trainee | drills=1' "status drills=1"

note "(7) drill-capture dummy @(19,22): unit_at finds dummy, play capture atk3>def2 -> CAPTURE+XP25 (+LEVEL lv2 via play xp_award) + TRAIN row"
run_cmd drill-capture 0 $S/o_cap.txt $T "$A" "$M" "$L" drill-capture trainee 19 22
has $S/o_cap.txt 'CAPTURED | trainee takes dummy' "play capture relayed"
has $S/o_cap.txt 'XPAWARD | trainee | +25 xp (capture)' "capture xp (xp_capture=25)"
has $S/o_cap.txt 'DRILLED | trainee capture:dummy' "DRILLED capture print"
has "$L" 'TRAIN | trainee | capture:dummy | turn | 3' "TRAIN row capture turn=3"
has "$L" 'LEVEL | trainee | 2' "play LEVELLED train ledger at lv2 (xp30 >= exp2=30 the_s_word)"

note "(8) drill-capture again on dead dummy -> REFUSE NONE (unit_at excludes dead), unchanged"
before=$(sha); run_cmd capture-dead 3 $S/o_cap2.txt $T "$A" "$M" "$L" drill-capture trainee 19 22
has $S/o_cap2.txt 'REFUSE | NONE' "dead dummy refuses"; sha_same "dead-capture" "$before"

note "(9) status after: drills>=2, xp>0"
run_cmd status2 0 $S/o_st2.txt $T "$A" "$M" "$L" status trainee
has $S/o_st2.txt 'XP | trainee | xp=30 | lv=2' "status xp=30 lv=2"
has $S/o_st2.txt 'TRAINED | trainee | drills=2' "status drills=2"
sum=$(awk -F'|' '$1~/^XP /{gsub(/ /,"",$3); s+=$3} END{print s}' "$L")
showsum=$($X "$A/data/classes.pdl" "$A/rules.pdl" "$L" show trainee | sed -n 's/.*xp=\([0-9]*\).*/\1/p')
[ "$sum" = 30 ] && [ "$showsum" = 30 ] && ok "XP row sum=$sum == xp_op show xp=$showsum" || bad "XP sum $sum vs show $showsum"

note "(10) promote trainee: derive-only exact rows; total matches show sum; no LEVEL row (play already LEVELed train ledger -> levelup nochange)"
before=$(sha)
run_cmd promote 0 $S/o_prom.txt $T "$A" "$M" "$L" promote trainee
sha_same "promote appends nothing" "$before"
has $S/o_prom.txt "PROMOTE | trainee | train=$L" "PROMOTE header"
has $S/o_prom.txt 'XP | trainee | 30 | train:2' "promote XP row total30 drills2"
hasnot $S/o_prom.txt 'LEVEL | trainee' "no LEVEL printed (nochange branch)"
promxp=$(sed -n 's/^XP | trainee | \([0-9]*\) | train:.*/\1/p' $S/o_prom.txt)
[ "$promxp" = "$showsum" ] && ok "promote XP total $promxp == xp_op show $showsum" || bad "promote XP $promxp vs show $showsum"

note "(11) promote untrained (dummy xp=0) -> NOTRAINED; promote ghost -> NOUNIT; both append nothing"
before=$(sha); run_cmd promote-untrained 3 $S/o_pu.txt $T "$A" "$M" "$L" promote dummy
has $S/o_pu.txt 'REFUSE | NOTRAINED' "NOTRAINED"; sha_same "NOTRAINED" "$before"
run_cmd promote-ghost 3 $S/o_pg.txt $T "$A" "$M" "$L" promote ghost
has $S/o_pg.txt 'REFUSE | NOUNIT' "NOUNIT"; sha_same "NOUNIT" "$before"

note "(12) simulate promotion: append printed XP rows to a COPY of tests/xp/wire_ledger_after.pdl shape (same unit id spawned there first)"
cp "$APP/tests/xp/wire_ledger_after.pdl" $S/game_promote.pdl
echo 'SPAWN | trainee | P1 | Actor1 | 0 | 5 | 5' >> $S/game_promote.pdl
echo "+ xp_op show trainee on game copy BEFORE promotion"
$X "$A/data/classes.pdl" "$A/rules.pdl" $S/game_promote.pdl show trainee; echo "exit=$?"
grep -E '^(XP|LEVEL|EFFECT) \| trainee \|' $S/o_prom.txt >> $S/game_promote.pdl
echo "--- game_promote.pdl tail:"; tail -n 4 $S/game_promote.pdl
echo "+ xp_op show trainee on game copy AFTER appended promotion rows"
gout=$($X "$A/data/classes.pdl" "$A/rules.pdl" $S/game_promote.pdl show trainee); echo "$gout"; echo "exit=$?"
echo "$gout" | grep -qF 'XP | trainee | xp=30 | lv=2' && ok "game copy reflects promoted xp=30 lv=2" || bad "game copy show: $gout"

note "(13) promote LEVEL/EFFECT branch: synthetic train ledger with XP but no LEVEL row (levelup has deltas)"
cat > $S/train2.pdl <<'EOF'
# train ledger (dojo authority, not a game ledger)
SEAT | P1 | NW | human | P1
SEAT | P2 | SE | ai | P2
SPAWN | student | P1 | Actor1 | 0 | 0 | 0
SPAWN | dummy | P2 | People2 | 0 | 1 | 0
TURN | 1 | P1 | 0
XP | student | 5 | skill
TRAIN | student | skill:bolt | turn | 1
XP | student | 25 | capture
TRAIN | student | capture:dummy | turn | 1
EOF
run_cmd promote2 0 $S/o_prom2.txt $T "$A" "$M" "$S/train2.pdl" promote student
has $S/o_prom2.txt 'XP | student | 30 | train:2' "promote2 XP row"
has $S/o_prom2.txt 'LEVEL | student | 2' "promote2 LEVEL row"
has $S/o_prom2.txt 'EFFECT | student | levelup | 50 | 43 | none | 0' "promote2 EFFECT mhp+50 mmp+43 (the_s_word lv1->2)"
cp "$APP/tests/xp/wire_ledger_after.pdl" $S/game_promote2.pdl
echo 'SPAWN | student | P1 | Actor1 | 0 | 5 | 5' >> $S/game_promote2.pdl
grep -E '^(XP|LEVEL|EFFECT) \| student \|' $S/o_prom2.txt >> $S/game_promote2.pdl
gout=$($X "$A/data/classes.pdl" "$A/rules.pdl" $S/game_promote2.pdl show student); echo "$gout"
echo "$gout" | grep -qF 'XP | student | xp=30 | lv=2' && ok "game copy2 reflects promoted xp=30 lv=2" || bad "game copy2 show: $gout"

note "final train ledger"; cat "$L"
echo "sha256 train.pdl: $(sha)"
echo "RESULT: pass=$PASSN fail=$FAILS"
[ $FAILS = 0 ]
