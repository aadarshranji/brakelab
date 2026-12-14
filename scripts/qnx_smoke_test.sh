#!/bin/sh
# qnx_smoke_test.sh - step-by-step check of BrakeLab ON the QNX 8.0 VM.
#
#   cd ~/brakelab
#   make qnx-native                 # or copy build/qnx from the host
#   sudo sh scripts/qnx_smoke_test.sh
#
# Each step prints what it runs, the real output, what you SHOULD see, and
# PASS/FAIL. Everything is also saved to docs/qnx_session.log, which is the
# evidence file for the hackathon (uname -a, pidin, slog2info are in it).
# PAUSE=1 sudo sh scripts/qnx_smoke_test.sh   waits for Enter after each step.
# UNVERIFIED ON QNX: written without access to a QNX VM. If a step fails,
# copy the whole output and send it back for a fix.

cd "$(dirname "$0")/.." || exit 1
if [ -z "${SMOKE_INNER:-}" ]; then
  OUT=${SMOKE_OUT:-docs/qnx_session.log}
  mkdir -p "$(dirname "$OUT")"
  SMOKE_INNER=1; export SMOKE_INNER
  sh "$0" "$@" 2>&1 | tee "$OUT"
  echo
  echo "Saved to $OUT. Copy it to your host and commit it (see docs/RUN_ON_QNX.md)."
  exit 0
fi

B=${B:-build/qnx}
LOG=/tmp/brakelab_smoke.log
IS_QNX=0; uname -s | grep -qi qnx && IS_QNX=1
PASSN=0; FAILN=0; STEPN=0
: > "$LOG"

step() { STEPN=$((STEPN+1)); printf '\n----- STEP %d: %s -----\n' "$STEPN" "$*"; }
run()  { echo "\$ $*"; sh -c "$*" 2>&1; }
expect() { echo "EXPECTED: $*"; }
ok()   { PASSN=$((PASSN+1)); echo "PASS: $*"; pause; }
bad()  { FAILN=$((FAILN+1)); echo "FAIL: $*"; pause; }
pause() { [ -n "${PAUSE:-}" ] && { printf '(Enter to continue) '; read -r _ </dev/tty; }; return 0; }
pidof_name() {
  if [ $IS_QNX = 1 ]; then pidin -f an 2>/dev/null | awk -v n="$1" '{ m=$2; sub(".*/","",m); if (m==n) { print $1; exit } }'
  else pgrep -x "$1" | head -1; fi
}
killname() {
  if [ $IS_QNX = 1 ]; then slay -s "$1" -f "$2" >/dev/null 2>&1; else pkill "-$1" -x "$2" 2>/dev/null; fi
}
logs_of() {
  if [ $IS_QNX = 1 ]; then slog2info -b "$1" 2>/dev/null; else grep "\[$1\]" "$LOG"; fi
}
cleanup() { killname TERM supervisord; sleep 0.3; for n in telemd absd plantd; do killname KILL $n; done; sleep 0.3; }
dist_of() { sed -n 's/.*stop_distance=\([0-9.]*\).*/\1/p'; }

echo "BrakeLab QNX smoke test   $(date)"

step "Which system is this?"
run "uname -a"
expect "a line starting with 'QNX' and a release like 8.0.0"
if [ $IS_QNX = 1 ]; then ok "running on QNX"; else bad "this is not QNX (fine only for testing the script)"; fi
run "id"
expect "uid=0(root) (use sudo, needed for /dev/brakelab/plant and priority 70)"
[ "$(id -u)" = 0 ] && ok "root" || bad "not root: rerun with sudo"
[ $IS_QNX = 1 ] && { run "pidin info | head -4"; run "pidin | grep -i slogger2 | head -2"; expect "a slogger2 line (the slog2 log service must run)"; }
for c in cc gcc clang; do command -v $c >/dev/null && run "$c --version | head -1"; done

step "Binaries built?"
run "ls -l $B/"
expect "plantd absd telemd ctl supervisord hogd brakesim"
if [ -x "$B/plantd" ] && [ -x "$B/absd" ] && [ -x "$B/ctl" ]; then ok "binaries present"
else bad "missing binaries: run 'make qnx-native' first"; echo "Stopping here."; exit 1; fi

step "Offline physics check (single process, no IPC)"
run "$B/brakesim 100 /tmp"
expect "a table where 'with ABS' is shorter than 'no ABS' on dry, wet and ice (dry about 46 vs 55 m)"
$B/brakesim 100 /tmp | grep -q "^dry" && ok "brakesim ran" || bad "brakesim failed"

cleanup
step "Start plantd: the plant as a resource manager at /dev/brakelab/plant"
echo "\$ $B/plantd -p 60 &"
"$B/plantd" -p 60 2>>"$LOG" &
sleep 0.6
if [ $IS_QNX = 1 ]; then
  run "ls -l /dev/brakelab/"
  expect "a 'plant' entry (crw-rw-rw- ... plant)"
  run "cat /dev/brakelab/plant"
  expect "t=... v=0.00 wheel_v=0.00 slip=0.000 ... surface=dry failsafe=0 stopped=1 stop_dist=-1.00"
  cat /dev/brakelab/plant 2>/dev/null | grep -q "wheel_v=" && ok "cat /dev/brakelab/plant works" || bad "cat /dev/brakelab/plant failed"
else
  run "$B/ctl read"
  $B/ctl read | grep -q "wheel_v=" && ok "plant answers" || bad "plant not answering"
fi

step "Start absd (200 Hz ABS loop driven by timer pulses) and look at process states"
echo "\$ $B/absd -p 50 &"
"$B/absd" -p 50 2>>"$LOG" &
sleep 0.8
if [ $IS_QNX = 1 ]; then
  run "pidin | awk 'NR==1 || /plantd|absd/'"
  expect "plantd prio 60f, absd prio 50f; states RECEIVE (waiting for a message/pulse) or REPLY (absd waiting on plantd)"
else
  run "ps -eLo pid,rtprio,stat,comm | awk 'NR==1 || /plantd|absd/'"
fi
[ -n "$(pidof_name absd)" ] && ok "absd running" || bad "absd not running (see $LOG)"

step "Panic stop on dry from 100 km/h WITH ABS"
R1=$("$B/ctl" run dry 100); echo "\$ $B/ctl run dry 100"; echo "$R1"
expect "RESULT surface=dry ... stop_distance about 46 m ... abs=ON"
D1=$(echo "$R1" | dist_of)
echo "$R1" | grep -q "abs=ON" && ok "ABS active, $D1 m" || bad "ABS was not active (VM too slow? see FAQ)"

step "slog2: the processes log to the QNX system logger"
if [ $IS_QNX = 1 ]; then
  run "slog2info -b absd | tail -3"
  expect "lines with 'absd up: prio 50, period 5000 us' and 'loop avg 5.0x ms ...'"
  slog2info -b absd 2>/dev/null | grep -q "absd up" && ok "slog2 works" || bad "no absd lines in slog2info (check slogger2 runs)"
else
  run "grep absd $LOG | tail -3"; ok "Linux log"
fi

step "kill -9 absd, same stop: plant must fall back to raw pedal (wheels lock)"
run "kill -9 $(pidof_name absd)"
sleep 0.3
R2=$("$B/ctl" run dry 100); echo "\$ $B/ctl run dry 100"; echo "$R2"
expect "abs=OFF/LOST (fail-safe raw pedal) and a LONGER stop (about 55 m)"
D2=$(echo "$R2" | dist_of)
if echo "$R2" | grep -q "LOST" && awk -v a="$D1" -v b="$D2" 'BEGIN{exit !(a<b)}'; then ok "ABS $D1 m < no ABS $D2 m"
else bad "expected fail-safe and a longer stop"; fi
cleanup

step "Supervisor: start everything, kill -9 absd, expect a restart"
echo "\$ $B/supervisord $B &"
"$B/supervisord" "$B" 2>>"$LOG" &
sleep 2
[ $IS_QNX = 1 ] && { run "ls /dev/name/local/brakelab/"; expect "supervisor  (the name_attach() name the heartbeat pulses go to)"; }
P1=$(pidof_name absd)
run "kill -9 $P1"
sleep 1
P2=$(pidof_name absd)
echo "absd pid before: $P1   after: $P2"
logs_of supervisord | tail -3
expect "'absd (pid $P1) died (signal 9), restarting' and a new pid"
[ -n "$P2" ] && [ "$P2" != "$P1" ] && ok "supervisor restarted absd" || bad "absd not restarted"

step "Telemetry CSV"
sleep 1
R3=$("$B/ctl" run wet 80); echo "$R3"
run "wc -l /tmp/brakelab.csv; head -3 /tmp/brakelab.csv"
expect "more than 50 lines starting with t,v,wheel_v,slip,..."
[ "$(wc -l < /tmp/brakelab.csv 2>/dev/null || echo 0)" -gt 50 ] && ok "CSV written" || bad "CSV short or missing"

step "Evidence snapshot: pidin and slog2info"
if [ $IS_QNX = 1 ]; then
  run "pidin | awk 'NR==1 || /plantd|absd|telemd|supervisord/'"
  run "slog2info | grep -E 'plantd|absd|supervisord|telemd' | tail -15"
fi
cleanup

printf '\n===== SUMMARY: %d passed, %d failed =====\n' "$PASSN" "$FAILN"
[ "$FAILN" = 0 ] && echo "ALL GOOD. Next: sudo sh scripts/run_demo.sh all" || echo "Some steps failed. Send docs/qnx_session.log back for a fix."
