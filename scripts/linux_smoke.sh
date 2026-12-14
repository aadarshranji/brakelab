#!/usr/bin/env bash
# linux_smoke.sh - runs the real multi-process BrakeLab on Linux (stand-ins)
# and checks: ABS stop is shorter than fail-safe stop, and the supervisor
# restarts absd after kill -9. Exits non-zero on any failure.
set -u
cd "$(dirname "$0")/.."
B=build/linux
LOG=build/smoke.log
mkdir -p build; : > "$LOG"
fail() { echo "SMOKE FAIL: $*"; echo "--- log ---"; cat "$LOG"; cleanup; exit 1; }
cleanup() { pkill -f "$B/supervisord" 2>/dev/null; pkill -f "$B/(plantd|absd|telemd)" 2>/dev/null; sleep 0.3; }
trap cleanup EXIT
cleanup

echo "== 1. plantd + absd + telemd, panic stop on dry with ABS"
$B/plantd 2>>"$LOG" & sleep 0.3
$B/absd 2>>"$LOG" &
ABS=$!
$B/telemd -q -o build/smoke_telem.csv 2>>"$LOG" &
sleep 0.5
$B/ctl read || fail "ctl read"
R1=$($B/ctl run dry 100) || fail "run with ABS"; echo "$R1"
D1=$(echo "$R1" | sed -n 's/.*stop_distance=\([0-9.]*\).*/\1/p')
echo "$R1" | grep -q "abs=ON" || fail "ABS should have been on"

echo "== 2. kill absd, same stop: plant must fall back to raw pedal (wheel locks)"
kill -9 $ABS; sleep 0.2
R2=$($B/ctl run dry 100) || fail "run without ABS"; echo "$R2"
D2=$(echo "$R2" | sed -n 's/.*stop_distance=\([0-9.]*\).*/\1/p')
echo "$R2" | grep -q "fail-safe" || fail "fail-safe should have been reported"
awk "BEGIN{exit !($D1 < $D2)}" || fail "ABS ($D1 m) should beat fail-safe ($D2 m)"
echo "   ABS $D1 m < fail-safe $D2 m  OK"
[ "$(wc -l < build/smoke_telem.csv)" -gt 50 ] || fail "telemetry CSV too short"
echo "   telemetry CSV rows: $(wc -l < build/smoke_telem.csv)  OK"
cleanup

echo "== 3. supervisor: kill -9 absd, expect automatic restart"
$B/supervisord 2>>"$LOG" &
sleep 1.5
P1=$(pgrep -f "$B/absd" | head -1); [ -n "$P1" ] || P1=$(pgrep -x absd | head -1)
[ -n "$P1" ] || fail "absd not started by supervisor"
kill -9 "$P1"; sleep 1.0
P2=$(pgrep -x absd | head -1)
[ -n "$P2" ] && [ "$P2" != "$P1" ] || fail "absd not restarted (old $P1 new ${P2:-none})"
grep -q "absd (pid $P1) died" "$LOG" || fail "no restart log line"
echo "   absd pid $P1 killed, restarted as pid $P2  OK"
R3=$($B/ctl run wet 80) || fail "run after restart"; echo "$R3"
echo "$R3" | grep -q "abs=ON" || fail "restarted absd should control the brakes"

echo "== 4. supervisor: freeze absd (SIGSTOP), expect heartbeat timeout restart"
kill -STOP "$P2"; sleep 1.2
P3=$(pgrep -x absd | head -1)
[ -n "$P3" ] && [ "$P3" != "$P2" ] || fail "hung absd not replaced"
grep -q "absd (pid $P2) missed heartbeats" "$LOG" || fail "no heartbeat log line"
echo "   frozen absd pid $P2 replaced by pid $P3  OK"
echo "SMOKE PASS"
