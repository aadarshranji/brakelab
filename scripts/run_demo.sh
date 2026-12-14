#!/bin/sh
# run_demo.sh - the three BrakeLab demos. Run ON the QNX 8.0 VM, as root:
#
#   sudo sh scripts/run_demo.sh abs     # 1. ABS vs no ABS on dry, wet, ice
#   sudo sh scripts/run_demo.sh kill    # 2. kill -9 the controller mid-stop, supervisor revives it
#   sudo sh scripts/run_demo.sh hog     # 3. CPU hog vs priorities, fixed with `on -p 58`
#   sudo sh scripts/run_demo.sh all     # all three, in order
#
# Live dashboard (optional): start `python3 host/dash_server.py` on the host
# first, then:  sudo DASH_HOST=192.168.122.1 sh scripts/run_demo.sh abs
#
# Root is needed because plantd attaches /dev/brakelab/plant and the
# supervisor uses priority 70 (QNX: priorities 64+ are privileged, `on` docs).
# Plain POSIX sh so it runs with QNX's default shell. On Linux it falls back
# to pkill/ps so the script logic can be tested with B=build/linux.
# UNVERIFIED ON QNX: written without access to a QNX VM.

cd "$(dirname "$0")/.." || exit 1
B=${B:-build/qnx}
LOG=${LOG:-/tmp/brakelab_demo.log}
HOG_SECS=${HOG_SECS:-8}
DASH_PORT=${DASH_PORT:-5555}
IS_QNX=0; uname -s | grep -qi qnx && IS_QNX=1

[ -x "$B/plantd" ] || { echo "No binaries in $B/. Build first: make qnx-native (on the VM) or make qnx (host)."; exit 1; }
if [ -n "${DASH_HOST:-}" ]; then
  BRAKELAB_DASH_HOST=$DASH_HOST; BRAKELAB_DASH_PORT=$DASH_PORT
  export BRAKELAB_DASH_HOST BRAKELAB_DASH_PORT
fi

say()  { printf '\n\033[1m== %s\033[0m\n' "$*"; }
note() { printf '   %s\n' "$*"; }

# ---- small helpers that hide QNX vs Linux differences ----
# QNX 8.0 utilities docs: slay (-s signal name, -f = no prompt if several
# match), pidin (-f an = pid + name; 'pidin info' has one ProcessorN line per
# CPU), on (-p priority; 64+ privileged), slog2info (-b buffer set).
killname() {            # killname SIGNAL name
  if [ $IS_QNX = 1 ]; then slay -s "$1" -f "$2" >/dev/null 2>&1
  else pkill "-$1" -x "$2" 2>/dev/null; fi
}
pidof_name() {          # first pid of a process name
  if [ $IS_QNX = 1 ]; then
    pidin -f an 2>/dev/null | awk -v n="$1" '{ m=$2; sub(".*/","",m); if (m==n) { print $1; exit } }'
  else pgrep -x "$1" | head -1; fi
}
plist() {               # show our processes (QNX: pidin shows state + priority)
  if [ $IS_QNX = 1 ]; then
    pidin 2>/dev/null | awk 'NR==1 || /plantd|absd|telemd|supervisord|hogd/'
  else ps -eLo pid,tid,rtprio,stat,comm | awk 'NR==1 || /plantd|absd|telemd|supervisord|hogd/'; fi
}
showlogs() {            # recent log lines from one program
  if [ $IS_QNX = 1 ] && command -v slog2info >/dev/null; then
    slog2info -b "$1" 2>/dev/null | tail -"${2:-6}"
  else grep "\[$1\]" "$LOG" | tail -"${2:-6}"; fi
}
hiprio() {              # run a command at a priority (QNX `on -p`), plain on Linux
  p=$1; shift
  if [ $IS_QNX = 1 ]; then on -p "$p" "$@"; else "$@"; fi
}
stop_all() {
  killname TERM supervisord; sleep 0.3
  for n in hogd telemd absd plantd; do killname KILL $n; done
  sleep 0.3
}
start_core() {          # plantd + absd + telemd without the supervisor
  "$B/plantd" -p 60 2>>"$LOG" &
  sleep 0.4
  "$B/absd" -p "${1:-50}" 2>>"$LOG" &
  "$B/telemd" -p 20 -q 2>>"$LOG" &
  sleep 0.6
}
dist_of() { sed -n 's/.*stop_distance=\([0-9.]*\).*/\1/p'; }
cpu_count() {
  n=""
  [ $IS_QNX = 1 ] && n=$(pidin info 2>/dev/null | grep -c '^ *Processor[0-9]')   # pidin docs: one 'ProcessorN:' line per CPU
  [ -z "$n" ] || [ "$n" = 0 ] && n=$(getconf _NPROCESSORS_ONLN 2>/dev/null)
  [ -z "$n" ] || [ "$n" = 0 ] && n=8                                               # mkqnximage default is 8 CPUs
  echo "$n"
}

# ---- demo 1 ----
demo_abs() {
  say "DEMO 1: ABS vs no ABS (panic stop from 100 km/h)"
  stop_all; start_core 50
  note "plant state via the resource manager (QNX: same as cat /dev/brakelab/plant):"
  "$B/ctl" read
  [ $IS_QNX = 1 ] && { note "cat /dev/brakelab/plant:"; cat /dev/brakelab/plant; }
  for s in dry wet ice; do
    r=$("$B/ctl" run $s 100); echo "   $r"; eval "abs_$s=\$(echo \"\$r\" | dist_of)"
  done
  say "Now kill the ABS controller. The plant falls back to raw pedal (wheels lock)."
  killname KILL absd; sleep 0.3
  for s in dry wet ice; do
    r=$("$B/ctl" run $s 100); echo "   $r"; eval "lock_$s=\$(echo \"\$r\" | dist_of)"
  done
  say "Result (simulated quarter car; stop distance from first pedal press)"
  printf '   %-5s | %-10s | %-14s | %s\n' road "with ABS" "ABS lost" "ABS saves"
  for s in dry wet ice; do
    eval "a=\$abs_$s; l=\$lock_$s"
    printf '   %-5s | %8s m | %12s m | %s\n' $s "$a" "$l" "$(awk -v a="$a" -v l="$l" 'BEGIN{ if (a>0&&l>0) printf "%.1f m", l-a; else print "?" }')"
  done
  note "EXPECTED: ABS shorter on every surface (Linux sim: dry ~46 vs ~55 m)."
  stop_all
}

# ---- demo 2 ----
demo_kill() {
  say "DEMO 2: fault isolation. kill -9 the ABS controller during a stop"
  stop_all
  "$B/supervisord" "$B" 2>>"$LOG" &
  sleep 2
  plist
  p1=$(pidof_name absd)
  note "absd pid is $p1. Starting a panic stop on wet, killing absd 1 s into it..."
  "$B/ctl" run wet 100 > /tmp/brakelab_kill_run.txt &
  cpid=$!
  sleep 1
  kill -9 "$p1"; note "kill -9 $p1 sent"
  wait $cpid
  echo "   $(cat /tmp/brakelab_kill_run.txt)"
  p2=$(pidof_name absd)
  note "absd pid is now $p2 (was $p1). The plant never stopped; the supervisor restarted absd."
  note "supervisor log (slog2info -b supervisord):"
  showlogs supervisord 4
  say "Freeze absd (SIGSTOP): it is alive but silent. Heartbeat pulses stop."
  kill -STOP "$p2"; sleep 1.5
  p3=$(pidof_name absd)
  note "absd pid is now $p3 (frozen one was $p2)"
  showlogs supervisord 2
  plist
  note "EXPECTED: 'absd (pid N) died (signal 9), restarting' and"
  note "          'absd (pid N) missed heartbeats, killing and restarting'; ctl result shows a few"
  note "          fail-safe samples, then ABS ON again."
  stop_all
}

# ---- demo 3 ----
demo_hog() {
  if [ $IS_QNX = 1 ] && [ -z "${BRAKELAB_HIPRIO:-}" ]; then
    # This script must outrank the hog or it would not get the CPU back.
    BRAKELAB_HIPRIO=1; export BRAKELAB_HIPRIO
    exec on -p 62 sh "$0" hog
  fi
  n=$(cpu_count)
  say "DEMO 3: real-time priorities. plantd 60, absd 50, hog 55 x $n threads (one per CPU)"
  [ $IS_QNX = 1 ] || note "(Linux: priorities need root + SCHED_FIFO; the effect here is not meaningful)"
  note "NOTE: over ssh the screen may freeze for ${HOG_SECS} s: the hog outranks sshd too. That is the point."
  stop_all; start_core 50
  r=$("$B/ctl" run dry 100); echo "   baseline, no hog:      $r"
  say "Start hogd at priority 55 (higher than absd 50), then brake"
  "$B/hogd" -p 55 -n "$n" -t "$HOG_SECS" 2>>"$LOG" &
  hp=$!; sleep 0.5
  r=$(hiprio 61 "$B/ctl" run dry 100); echo "   hog 55 > absd 50:      $r"
  wait $hp
  showlogs absd 2
  say "Restart absd with 'on -p 58' (now higher than the hog) and brake again"
  killname KILL absd; sleep 0.2
  hiprio 58 "$B/absd" 2>>"$LOG" &      # no -p flag: absd keeps the priority 'on' gave it
  sleep 0.5
  "$B/hogd" -p 55 -n "$n" -t "$HOG_SECS" 2>>"$LOG" &
  hp=$!; sleep 0.5
  r=$(hiprio 61 "$B/ctl" run dry 100); echo "   absd 58 > hog 55:      $r"
  wait $hp
  plist
  note "EXPECTED: with the hog above absd, the stop shows ABS OFF/LOST or many failsafe_samples and"
  note "          ctrl_misses climbing, and a longer stop. With absd at 58 the stop matches the baseline."
  note "          Timing is in a VM (QEMU), not a hard real-time measurement."
  stop_all
}

: > "$LOG"
case "${1:-}" in
  abs)  demo_abs ;;
  kill) demo_kill ;;
  hog)  demo_hog ;;
  all)  demo_abs; demo_kill; demo_hog ;;   # demo_hog re-runs itself at priority 62 on QNX
  *)    echo "usage: sudo sh scripts/run_demo.sh abs|kill|hog|all"; exit 2 ;;
esac
echo
echo "Full log: $LOG   (QNX system log: slog2info | grep -E 'absd|plantd|supervisord')"
