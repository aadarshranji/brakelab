# Notes for the writer: BrakeLab

Audience of your guide: Aadarsh, mechanical engineering student, beginner
coder, solo, deadline **Dec 15 2026, 2:00 pm US Eastern = 11:00 pm Dubai =
6:00 am Dec 16 Sydney**. Keep it plain English, numbered steps, no em dashes.
All paths below are relative to the project folder `brakelab/`.

## 1. What it is (one paragraph)

BrakeLab is a simulated car doing an emergency stop on dry, wet and icy roads,
with an anti-lock brake (ABS) controller that keeps the wheels from locking.
The interesting part is how it is built: the car physics, the ABS controller, a
supervisor and a telemetry sender are separate QNX processes that talk using
QNX's own tools (a resource manager that makes the car look like a file at
`/dev/brakelab/plant`, kernel timer "pulses" that wake the controller 200
times a second, message passing, slog2 logging). Three demos show the payoff:
ABS stops 16 to 21 percent shorter, killing the controller mid-stop does not
crash anything (a supervisor brings it back), and a higher-priority CPU hog
starves the controller until it is restarted with a higher priority.

## 2. Why judges should care

- The judges are QNX staff. They want projects that use what makes QNX
  different, not "a C program that happens to run on QNX". BrakeLab uses a
  resource manager, timer pulses, message passing, named channels, slog2 and
  priority scheduling, and shows each one doing a job.
- Cars are QNX's biggest market (QNX says 275 million vehicles), so an
  automotive brake demo fits the Automotive & Mobility category.
- The demos are visual: a live dashboard, a stop-distance table, a crash and
  recovery, a priority fight.
- The README has an "Evidence of QNX use" table pointing at exact files and
  functions, which the rules ask for.

## 3. Category to pick on Devpost

**Automotive & Mobility.** Also mention the bonus prize "Best use of
QNX-specific technologies" in the description (no separate form choice was
found for bonus prizes, so the writer should tell him to check the form).

## 4. Every command, in order

### Part A: Linux check (optional, on the Ubuntu host, about 10 min)

```bash
cd ~/brakelab
make test
```
He should see, near the end: `12 passed, 0 failed`, `13 passed, 0 failed`,
`SMOKE PASS`, `DASH E2E PASS`.

```bash
make demo
```
He should see the table: dry 55.3 m without ABS vs 46.2 m with ABS, wet 97.4
vs 78.0, ice 316.6 vs 250.0. A picture is written to
`build/out/brakelab_comparison.png`.

### Part B: QNX (the real thing). Follow docs/RUN_ON_QNX.md, summary here

| # | Where | Command | What he should see | Time |
|---|---|---|---|---|
| 1 | browser | Get a myQNX account and the free non-commercial QNX Everywhere licence: https://qnx.software/en/developers/get-started/qnx-everywhere (codelab: https://qnx.github.io/codelabs/get-non-commercial-qnx-license/) | licence active on his account | 15 min, plus waiting for approval |
| 2 | host | Install QNX Software Center, SDP 8.0 and the QEMU image package `com.qnx.qnx800.quickstart.qemu`, then `./unpack_qemu_image.sh` (codelab: https://qnx.github.io/codelabs/setup-qsti-qemu-on-ubuntu/) | files in `~/qnx800/images/qemu` | 45 to 90 min (downloads) |
| 3 | host | `source ~/qnx800/qnxsdp-env.sh`, `cd ~/qnx800/images/qemu`, `mkqnximage --run` | QNX boots, login prompt; console login root / root | 10 min |
| 4 | host, 2nd terminal | `VM_IP=$(mkqnximage --getip); echo $VM_IP` | something like 192.168.122.42 | 1 min |
| 5 | host | `ssh qnxuser@$VM_IP` (password qnxuser), `uname -a`, `exit` | a line starting with QNX, 8.0.0 | 2 min |
| 6 | host | `cd ~/brakelab && scripts/deploy_to_vm.sh $VM_IP` | `Done. Next steps ...` plus the host bridge IP (usually 192.168.122.1, write it down) | 2 min |
| 7 | VM (ssh) | `cd ~/brakelab && make qnx-native` (if cc missing: `make qnx-native QNCC=gcc` or `QNCC=clang`) | compile lines then `QNX binaries in build/qnx/` | 2 min, more if errors |
| 8 | VM | `sudo sh scripts/qnx_smoke_test.sh` (sudo password qnxuser) | 11 steps each ending PASS, `SUMMARY: 11 passed, 0 failed`; output saved to `docs/qnx_session.log` | 3 min |
| 9 | host | `python3 host/dash_server.py`, then open http://localhost:8080 | `[dash] waiting for telemd on tcp 0.0.0.0:5555`; page says "waiting for telemd" | 2 min |
| 10 | VM | `sudo DASH_HOST=192.168.122.1 sh scripts/run_demo.sh abs` | 3 stops `abs=ON`, 3 stops `abs=OFF/LOST`, then a table where ABS is shorter on every road; dashboard updates live | 3 min |
| 11 | VM | `sudo DASH_HOST=192.168.122.1 sh scripts/run_demo.sh kill` | `kill -9 ... sent`, `absd pid is now N (was M)`, slog2 line `absd (pid M) died (signal 9), restarting`, then `missed heartbeats, killing and restarting` | 1 min |
| 12 | VM | `sudo DASH_HOST=192.168.122.1 sh scripts/run_demo.sh hog` | baseline about 46 m; with hog: `OFF/LOST` or many failsafe samples and a longer stop; after `on -p 58`: back to about 46 m. Screen may freeze about 8 s over ssh (expected) | 1 min |
| 13 | VM | `sudo sh scripts/run_demo.sh all 2>&1 \| tee -a docs/qnx_session.log` | all three demos again, appended to the log | 5 min |
| 14 | host | `scp qnxuser@$VM_IP:brakelab/docs/qnx_session.log docs/qnx_session.log` then commit and push | log on GitHub starts with `uname -a` showing QNX | 2 min |

Path B instead of step 7 (only if building on the VM fails): on the host,
`source ~/qnx800/qnxsdp-env.sh && make qnx`, then step 6 again.

If any step prints errors: copy the WHOLE output and paste it back to the AI
for a fix. Compile errors in step 7 are the most likely problem (see risks).

## 5. Tested vs untested (be clear about this in the guide)

Tested (on Linux, by the builder, passing):
- Physics and ABS logic: 25 unit checks (`make test`).
- Multi-process run with Linux stand-ins: ABS stop about 46 m, fail-safe
  after `kill -9` 55.3 m, supervisor restarts a killed controller and a
  frozen one (`scripts/linux_smoke.sh`).
- Live dashboard end to end: telemd sends JSON over TCP to
  `host/dash_server.py`, the API reports samples, both stops are detected,
  the "ABS lost" stop is flagged (`scripts/dash_e2e_test.sh`). Page rendered
  in headless Chrome, screenshot in `docs/img/dashboard_linux_dev.png`.
- The logic of `run_demo.sh` and `qnx_smoke_test.sh` was run on Linux with
  the Linux binaries (`B=build/linux`), using fallbacks for QNX-only tools.

NOT tested (never done, nobody has a QNX VM yet):
- Compiling the QNX layer (`src/qnx/*.c`) with qcc or the VM's gcc. It only
  passed a syntax check against home-made fake headers. Every QNX API call was
  checked against the QNX 8.0 docs and each file cites its doc pages, but
  first compiles usually find a few small errors.
- Running anything on QNX: the resource manager, timer pulses, slog2, the
  supervisor's name_attach heartbeats, the demos, the dashboard over the
  QEMU bridge.
- QNX tool details used by scripts: `pidin -f an`, `slay -f`, `on -p`,
  `slog2info -b` (all from QNX docs, never run).
- How strong the hog demo is inside QEMU (depends on QEMU CPU scheduling).
- The demo-3 Linux result is meaningless (the cloud sandbox ignores real-time
  priorities), so do not quote it.

## 6. What Aadarsh must do himself

1. Get the myQNX account and licence (only he can, it is tied to his identity).
2. Install the SDP and run the VM on an Ubuntu 22.04/24.04 machine (or
   Windows 11 with WSL, official codelab https://qnx.github.io/codelabs/qsti-qemu-on-wsl/).
3. Build and run on the VM (steps 6 to 14), paste any errors back for fixes.
4. Commit the real `docs/qnx_session.log`. Never hand-edit it.
5. Put the code on a **public GitHub repo** with the MIT LICENSE visible.
6. Record the video (shot list in README, section "Demo video plan"):
   under 3 minutes, QNX terminal with `uname -a` in the first 20 seconds, no
   music, upload to YouTube as public. Simple free recorder: OBS Studio or
   Ubuntu's built-in screen recorder (press Print Screen, then pick the video option).
7. Fill in the Devpost form (suggested text below) and submit at least 6
   hours before the deadline.
8. After recording, fill in the video timestamps table in `docs/EVIDENCE.md`.

### Suggested Devpost text

- **Project name:** BrakeLab: an ABS brake controller built from QNX processes
- **Tagline (short):** A simulated car's anti-lock brakes, split into QNX processes that survive crashes and keep their deadlines.
- **Category:** Automotive & Mobility
- **Inspiration:** Cars are where QNX lives. I wanted to see for myself why a brake system would be built from small separate processes on a real-time OS instead of one big program.
- **What it does:** A simulated car brakes hard on dry, wet and icy roads. An ABS controller running 200 times a second keeps the wheels from locking, cutting stopping distance by 16 to 21 percent in the simulation. Kill the controller mid-stop and the car falls back to plain braking while a supervisor restarts it. Add a CPU hog with a higher priority and the controller starts missing deadlines, until it is restarted with a higher priority using `on -p`. A live web dashboard shows wheel speed, slip, ABS state and stopping distance.
- **How we built it:** C on QNX 8.0 in the QEMU quick start image. The car is a resource manager at /dev/brakelab/plant (so `cat` works), the controller is woken by kernel timer pulses and talks to the car with devctl (message passing), the supervisor listens for heartbeat pulses on a name_attach channel, everything logs to slog2. Core physics and control are plain C with unit tests. Built with AI coding assistants under my direction (see README).
- **Challenges:** Learning QNX concepts (resource managers, pulses, priorities) as a mechanical engineering student, and getting a QNX VM running.
- **Accomplishments:** The fault isolation demo: kill -9 the brake controller and the car still stops.
- **What we learned:** Real-time means predictable, not fast; a microkernel lets one part crash without taking the rest down.
- **What's next:** A PI slip controller, a CAN-style message bus between processes, running on a Raspberry Pi with QNX.
- **Built with:** qnx, c, qemu, python, javascript
- **Evidence of QNX use:** paste the table from README.md "Evidence of QNX use" and add "Real VM output: docs/qnx_session.log".
- **Repo URL / video URL:** his GitHub and YouTube links.

(Writer: remind him to only claim what he actually saw on his VM. If a demo
did not work on QNX, leave it out of the description and the video.)

## 7. Risks

| Risk | What to do |
|---|---|
| QNX setup takes too long (licence approval, Ubuntu needed) | Start step 1 today. If stuck more than a day, ask in the QNX Discord https://discord.gg/Jj4EkkrFTT |
| First QNX compile fails | Expected to be small fixes. Paste the full error output back to the AI. Most likely spots: `src/qnx/plant_resmgr.c` (resource manager structs), `src/qnx/log_slog2.c`, the `-lsocket` link flag |
| Hog demo shows little effect in QEMU | Try `HOG_SECS=12`, run from the QEMU console instead of ssh. If still weak, show demos 1 and 2 in the video and mention demo 3 briefly |
| Dashboard cannot connect from the VM | Use the host's virbr0 IP for DASH_HOST, allow port 5555 in ufw. The demos work without the dashboard, it is a bonus |
| Screen freezes in the hog demo | Expected for about 8 s |
| Overclaiming | Never say "safety certified" or quote timing as real-time guarantees; say "in a VM". Results table in README is from the Linux simulation and is labelled that way |
| Deadline | Submit by Dec 15 afternoon Dubai time, not at 10:59 pm |

## 8. Time estimate

| Task | Time |
|---|---|
| Linux check (optional) | 10 min |
| myQNX account + licence | 15 min + approval wait |
| SDP + QEMU install and first boot | 1 to 2 h |
| Deploy, build, smoke test | 20 min (plus 30 to 60 min if compile fixes are needed) |
| Dashboard + three demos + log capture | 30 min |
| Video recording and upload | 1 to 1.5 h |
| GitHub repo + Devpost form | 45 min |
| **Total** | **about 4.5 to 6.5 hours**, spread over 2 days because of the licence wait |

## 9. Key files to point him at

- `README.md` (pitch, evidence table, results, video plan)
- `docs/RUN_ON_QNX.md` (full step-by-step with troubleshooting)
- `docs/EVIDENCE.md` (feature to code map, doc page per API)
- `docs/architecture.svg` / `docs/img/architecture.png` (diagram for the video)
- `docs/qnx_session.log` (empty, he fills it from the VM)
- `scripts/qnx_smoke_test.sh`, `scripts/run_demo.sh`, `scripts/deploy_to_vm.sh`
- `host/dash_server.py`, `host/dashboard.html` (live dashboard)
