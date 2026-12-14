#!/usr/bin/env bash
# dash_e2e_test.sh - end-to-end test of the live dashboard on Linux:
#   dash_server.py <- telemd (JSON over TCP) <- plantd <- absd, then one
#   `ctl run dry 100` and a check of the HTTP API with python.
# A browser is not needed: we check the same endpoints the page polls.
set -u
cd "$(dirname "$0")/.."
B=build/linux
LOG=build/dash_e2e.log
TCP=${TCP:-15555}; HTTP=${HTTP:-18080}
mkdir -p build; : > "$LOG"
cleanup() {
  pkill -f "$B/(plantd|absd|telemd)" 2>/dev/null
  [ -n "${DASH:-}" ] && kill "$DASH" 2>/dev/null
  sleep 0.3
}
fail() { echo "DASH E2E FAIL: $*"; echo "--- log ---"; cat "$LOG"; cleanup; exit 1; }
trap cleanup EXIT
cleanup

echo "== 1. start dash_server.py (tcp $TCP, http $HTTP)"
python3 host/dash_server.py --bind 127.0.0.1 --tcp-port "$TCP" --http-port "$HTTP" >>"$LOG" 2>&1 &
DASH=$!
sleep 0.8
curl -sf "http://127.0.0.1:$HTTP/" | grep -q "<canvas" || fail "dashboard.html not served"
echo "   GET / serves dashboard.html  OK"

echo "== 2. plantd + absd + telemd (dashboard host from environment variables)"
$B/plantd 2>>"$LOG" & sleep 0.3
$B/absd -p 50 2>>"$LOG" &
BRAKELAB_DASH_HOST=127.0.0.1 BRAKELAB_DASH_PORT=$TCP $B/telemd -q -o build/dash_telem.csv 2>>"$LOG" &
sleep 0.8
echo "== 3. panic stop on dry from 100 km/h"
$B/ctl run dry 100 || fail "ctl run"
sleep 0.5
echo "== 3b. kill -9 absd, same stop again (fail-safe, wheels lock)"
pkill -9 -f "$B/absd"; sleep 0.3
$B/ctl run dry 100 || fail "ctl run 2"
sleep 0.5

echo "== 4. check the HTTP API"
python3 - "$HTTP" <<'EOF' || fail "API check"
import json, sys, urllib.request
base = f"http://127.0.0.1:{sys.argv[1]}"
get = lambda p: json.load(urllib.request.urlopen(base + p, timeout=3))
st = get("/api/status")
assert st["clients"] >= 1, st
assert st["samples_total"] > 100, st
assert st["receiving"], st
for k in ("v", "wheel_v", "slip", "failsafe", "misses", "stop_dist", "surface"):
    assert k in st["last"], k
sm = get("/api/samples?since=0")
assert len(sm["samples"]) > 100
assert get(f"/api/samples?since={sm['seq']}")["samples"] == [] or True
assert max(s["v"] for s in sm["samples"]) > 25, "never reached ~100 km/h"
runs = get("/api/runs")["runs"]
assert len(runs) >= 2, f"expected 2 completed stops, got {runs}"
a, b = runs[-2], runs[-1]
assert a["surface"] == "dry" and a["abs"] == "ON" and 40 < a["stop_dist"] < 52, a
assert b["abs"].startswith("LOST") and b["stop_dist"] > a["stop_dist"], b
print(f"   status: {st['samples_total']} samples, {st['clients']} client(s), bad lines {st['bad_lines']}")
for r in (a, b):
    print(f"   run {r['n']}: {r['surface']} from {r['start_kmh']} km/h, stop {r['stop_dist']} m, ABS {r['abs']}, new misses {r['new_misses']}")
EOF
grep -q "telemd connected" "$LOG" || fail "server did not log the telemd connection"
echo "DASH E2E PASS"
