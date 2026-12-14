#!/bin/sh
# video_demo.sh - narrated demo for the hackathon video. Runs ON the QNX 8.0 target.
cd "$(dirname "$0")/.." || exit 1
banner() { echo; echo "================================================================"; echo "  $*"; echo "================================================================"; }
run() { echo; echo "$ $*"; sh -c "$*"; }
clear
banner "BrakeLab: ABS brakes as QNX processes"
echo "  Resource manager plant, 200 Hz ABS controller on timer pulses, supervisor"
echo "  Running live on QNX 8.0 (QNX OS in a VirtualBox VM, built with qcc)"
run "uname -a"
run "pidin info | head -3"
sleep 4
banner "Demo 1: stop from 100 km/h, ABS on vs ABS lost  |  Demo 2: kill -9 the controller, watch QNX recover"
sleep 3
sh scripts/run_demo.sh abs
sleep 2
sh scripts/run_demo.sh kill
banner "QNX system log (slog2info), last lines from our processes"
slog2info 2>/dev/null | tail -8
banner "Done. Source, build steps and evidence log in the GitHub repo."
sleep 5
