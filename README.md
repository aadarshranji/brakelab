# BrakeLab: an anti-lock brake controller split into QNX processes

**Category:** Automotive & Mobility (also aimed at "Best use of QNX-specific technologies")
**Target:** QNX 8.0, x86_64, QEMU quick start image. **License:** MIT.

BrakeLab shows why cars run QNX. A simulated car brakes hard on dry, wet and
icy roads. The physics, the anti-lock brake (ABS) controller, a supervisor and
a telemetry streamer each run as a **separate QNX process**:

- the car ("plant") is a **resource manager** at `/dev/brakelab/plant`, so
  `cat /dev/brakelab/plant` just works,
- the ABS controller runs at 200 Hz, woken by **kernel timer pulses**,
- it talks to the plant with `devctl()`, which QNX turns into **message passing**,
- a supervisor gets **heartbeat pulses** and restarts anything that dies or hangs,
- everything logs to **slog2**.

One demo then proves three QNX ideas:

1. **ABS works:** stops are 16 to 21 percent shorter than with locked wheels.
2. **Fault isolation:** `kill -9` the controller in the middle of a stop. The
   plant falls back to raw pedal braking for a moment, the supervisor restarts
   the controller, and the car keeps braking. Nothing else crashes.
3. **Real-time priorities:** a CPU hog with a higher priority starves the
   controller (deadline misses, longer stop). Restart the controller with
   `on -p 58` and it wins again, even with the hog still running.

A live web dashboard on the host shows vehicle vs wheel speed, slip, ABS
on/lost, deadline misses and stopping distance.

![Architecture](docs/img/architecture.png)

> **Status, honestly:** the Linux development build is complete and tested.
> The QNX layer (`src/qnx/`) was written against the QNX 8.0 docs and
> syntax-checked on Linux against stand-in headers. **It has not yet been
> compiled or run on QNX.** The real QNX run and its output go in
> `docs/qnx_session.log` (empty until then). See `docs/RUN_ON_QNX.md`.

## Verified on QNX 8.0

Built with `qcc` (QNX SDP 8.0, `gcc_ntox86_64`) on a Windows host and run on a QNX 8.0 x86_64 VM (VirtualBox image made with `mkqnximage`). `scripts/qnx_smoke_test.sh` on the target: **11/11 PASS** ([docs/qnx_session.log](docs/qnx_session.log)).

| Check on QNX 8.0 | Result |
|---|---|
| `cat /dev/brakelab/plant` (resource manager) | works |
| Panic stop from 100 km/h, dry, ABS on vs ABS lost | **46.2 m vs 55.3 m** |
| `kill -9` the ABS controller mid-stop | supervisor restarts it, plant falls back to fail-safe braking |
| Freeze the controller (SIGSTOP) | heartbeat pulses stop, supervisor restarts it |
| slog2 logging (`slog2info`) | works |

Timings are measured in a VM, not hard real-time numbers. The CPU-hog priority demo (`run_demo.sh hog`) is included but was not reliable in the VirtualBox VM, so it is not shown in the video.

## What it shows

```
                  supervisord (prio 70)  <-- heartbeat pulses ------------+
                   | posix_spawn / restart                                 |
       +-----------+------------+----------------------+                   |
       v                        v                      v                   |
  absd (prio 50) --devctl--> plantd (prio 60) <--devctl-- telemd (prio 20) |
  200 Hz ABS loop   (MsgSend)  resource manager          50 Hz sampler ----+
  timer pulses      <--reply-- /dev/brakelab/plant       CSV + JSON over TCP
       |                        1 kHz car physics                |
       +-- heartbeat pulse --> supervisord                        v
                                                     host: dash_server.py
  hogd (prio 55, demo 3)                             browser dashboard
```

If the plant hears nothing from the controller for 50 ms it applies the raw
pedal torque (wheels lock). That is the visible effect of killing the
controller.

## Quick start

### Linux development build (no QNX needed, 2 minutes)

```bash
make test        # unit tests, multi-process smoke test, dashboard end-to-end test
make demo        # offline ABS vs no-ABS table + plot in build/out/
```

Live dashboard on Linux:

```bash
make linux
python3 host/dash_server.py &                      # http://localhost:8080
build/linux/plantd & build/linux/absd -p 50 &
BRAKELAB_DASH_HOST=127.0.0.1 build/linux/telemd -q &
build/linux/ctl run dry 100                        # watch the browser
```

The Linux build uses stand-ins (Unix sockets instead of message passing,
timerfd instead of timer pulses, stderr instead of slog2). It exists so the
logic can be tested anywhere. It is **not** the submission's evidence.

### QNX 8.0 (the real target)

Full beginner steps, expected output and troubleshooting: **[docs/RUN_ON_QNX.md](docs/RUN_ON_QNX.md)**.

```bash
# host: start the QNX VM, then
VM_IP=$(mkqnximage --getip)
scripts/deploy_to_vm.sh $VM_IP
# on the VM (ssh qnxuser@$VM_IP)
cd ~/brakelab
make qnx-native                     # build on the VM (or 'make qnx' on the host with qcc)
sudo sh scripts/qnx_smoke_test.sh   # step by step, writes docs/qnx_session.log
sudo DASH_HOST=192.168.122.1 sh scripts/run_demo.sh all
```

## Evidence of QNX use

| What | Where |
|---|---|
| Resource manager `/dev/brakelab/plant` | `src/qnx/plant_resmgr.c`: `main()` (`resmgr_attach`, `iofunc_func_init`), `io_read()`, `io_devctl()` |
| devctl command set | `src/qnx/plant_devctl.h` (`__DIOF` / `__DIOT`), client `src/qnx/device_qnx.c`: `plant_cmd()` |
| Timer pulses driving the 200 Hz loop | `src/qnx/timer_qnx.c`: `ticker_start()` (`timer_create` + `SIGEV_PULSE_INIT`), `ticker_wait()` (`MsgReceive`) |
| 1 kHz physics tick inside the resmgr dispatch loop | `src/qnx/plant_resmgr.c`: `main()` (`pulse_attach`, `message_connect`, `dispatch_block`) |
| Named channel + heartbeat pulses | `src/qnx/ipc_qnx.c`: `name_attach`, `name_open`, `MsgSendPulse`, `TimerTimeout` |
| Supervisor restart (fault isolation) | `src/app/supervisord.c`: `start()` (`posix_spawn`), heartbeat timeout loop |
| slog2 logging | `src/qnx/log_slog2.c`: `slog2_register`, `slog2c` (`<sys/slog2.h>`) |
| SCHED_FIFO priorities, `on -p` | `src/platform/rtprio.c`, `src/app/absd.c`, `src/app/hogd.c`, `scripts/run_demo.sh` (`demo_hog`) |
| Build for QNX 8.0 | `Makefile` targets `qnx` (`qcc -Vgcc_ntox86_64 ... -lslog2 -lsocket`) and `qnx-native` |
| Run on QNX 8.0 QEMU | `docs/RUN_ON_QNX.md`, `scripts/qnx_smoke_test.sh`, `scripts/run_demo.sh` |
| Real terminal output from the VM | `docs/qnx_session.log` (`uname -a`, `pidin`, `slog2info`; filled in from the VM) |

More detail, with the QNX doc page behind every API call: [docs/EVIDENCE.md](docs/EVIDENCE.md).

## Results (Linux simulation, not QNX)

Panic stop from 100 km/h, simulated quarter car, `make demo` on Linux:

| Road | No ABS (wheel locks) | With ABS | ABS saves |
|---|---|---|---|
| dry | 55.3 m in 3.98 s | 46.2 m in 3.25 s | 9.1 m (16%) |
| wet | 97.4 m in 7.01 s | 78.0 m in 5.73 s | 19.3 m (20%) |
| ice | 316.6 m in 22.77 s | 250.0 m in 18.61 s | 66.7 m (21%) |

![ABS vs no ABS](docs/img/brakelab_comparison_linux_sim.png)

These numbers come from the physics model, so they should match on QNX within
a fraction of a metre. The multi-process smoke test on Linux gives the same
picture: about 46 m with the ABS process running, 55.3 m after `kill -9`.
Timing results (deadline misses, the hog demo) only mean something on QNX and
will be described as measured "in a VM". The tyre model is a simplified
textbook curve; this is a teaching demo, not a validated vehicle model, and
nothing here is safety certified.

Dashboard during a Linux dev run (ABS stop, then a stop with the controller killed):

![Dashboard](docs/img/dashboard_linux_dev.png)

## Repository layout

```
src/core/      portable physics, ABS controller, metrics, plant logic (unit tested)
src/platform/  small interfaces: device.h ipc.h timer.h log.h rtprio.h
src/qnx/       QNX layer: resource manager, devctl client, timer pulses, name_attach pulses, slog2
src/posix/     Linux stand-ins with the same interfaces (dev and testing only)
src/app/       the processes: absd telemd supervisord ctl hogd brakesim
host/          dash_server.py + dashboard.html (live view), plot_run.py (offline plot)
scripts/       qnx_smoke_test.sh run_demo.sh deploy_to_vm.sh (QNX); linux_smoke.sh dash_e2e_test.sh (Linux)
tests/         unit tests
tools/qnx_stub_include/  fake QNX headers used ONLY for `make qnx-syntax` on Linux
docs/          RUN_ON_QNX.md EVIDENCE.md architecture.svg qnx_session.log
```

## How this was built (AI-assisted)

I am a mechanical engineering student and a beginner programmer. BrakeLab was
built with AI coding assistants (Claude) doing most of the code writing, under
my direction: I chose the idea (an automotive brake system, because it shows
off real-time behaviour), set the requirements, ran the builds and demos, and
recorded the video. What the AI did: wrote the C code, the tests, the scripts
and the docs; checked each QNX API against the QNX 8.0 documentation; and
tested the logic on Linux. What it could not do: compile or run on QNX, so the
real QNX build and every result in `docs/qnx_session.log` come from my own VM.
Bugs found on QNX were fixed in the same loop (paste error, get fix, rebuild).

## Demo video plan (under 3 minutes)

| Time | Shot |
|---|---|
| 0:00 to 0:20 | QNX VM terminal: `uname -a` (shows QNX 8.0), then `pidin | grep -E "plantd|absd"` with BrakeLab running. Voice: "This is BrakeLab, an ABS brake controller running as separate processes on QNX 8.0." |
| 0:20 to 0:40 | Architecture picture (docs/img/architecture.png), 15 seconds: plant resource manager, 200 Hz controller on timer pulses, supervisor. |
| 0:40 to 1:05 | `cat /dev/brakelab/plant` on the VM: "the car is a file". |
| 1:05 to 1:40 | Demo 1 with the dashboard beside the terminal: ABS stop on dry (wheel speed wobbles, slip in the green band), then the result table. |
| 1:40 to 2:15 | Demo 2: `kill -9` absd mid-stop, red "ABS lost" flash on the dashboard, `slog2info -b supervisord` shows the restart, new pid in `pidin`. |
| 2:15 to 2:50 | Demo 3: hog at 55 starves absd at 50 (deadline misses climb, longer stop), then `on -p 58 absd` and the stop is back to normal. Say "measured in a VM". |
| 2:50 to 3:00 | GitHub repo page with the Evidence of QNX use table. |

No music, no logos beyond the real terminal output. Keep it under 3:00.

## License

MIT, see [LICENSE](LICENSE). Copyright (c) 2026 Aadarsh Ranjith.
