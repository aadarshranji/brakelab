# Running BrakeLab on QNX 8.0 (beginner guide)

This guide takes you from nothing to BrakeLab running on QNX 8.0 in a QEMU
virtual machine, with the three demos and an evidence log for the hackathon.

**Honesty note.** BrakeLab's QNX code was written and syntax-checked on Linux
against stand-in headers. It has **not yet been compiled or run on QNX**.
Steps marked **(UNVERIFIED)** come from QNX docs and codelabs but nobody on
this project has tried them yet. If a step fails, copy the full error text and
send it back: fixes are usually small.

Time needed: about 2 to 3 hours the first time (most of it is downloads and
setting up QNX), then about 15 minutes per demo run.

---

## What you need

- A PC running **Ubuntu 22.04 or 24.04** (this is what the QNX QEMU image
  docs list). On Windows 11 you can use WSL instead, following the official
  codelab: https://qnx.github.io/codelabs/qsti-qemu-on-wsl/ **(UNVERIFIED for this project)**
- About 20 GB free disk space, 8 GB RAM or more, and hardware virtualization
  turned on in the BIOS (Intel VT-x or AMD-V).
- If you use Ubuntu with GNOME, log in with an X11 session, not Wayland (the
  QNX troubleshooting page says Alt keys may not work on Wayland).

Words you will see:

| Word | Meaning |
|---|---|
| host | your Ubuntu PC |
| VM | the QNX 8.0 virtual machine running inside QEMU on your host |
| SDP | QNX Software Development Platform 8.0 (compiler, tools, images) |
| `$VM_IP` | the VM's network address, something like `192.168.122.42` |

---

## Step 1. Get a myQNX account and the free QNX Everywhere licence (human step)

1. Go to https://qnx.software/en/developers/get-started/qnx-everywhere
2. Create a myQNX account and request the free **non-commercial** licence for
   QNX SDP 8.0.
3. Official walkthrough: https://qnx.github.io/codelabs/get-non-commercial-qnx-license/

Expected: an email or account page showing an active non-commercial QNX SDP
8.0 licence. Approval may not be instant, so do this first.

## Step 2. Install the QNX Software Center, SDP 8.0 and the QEMU image

Follow the official codelab, it has screenshots:
https://qnx.github.io/codelabs/setup-qsti-qemu-on-ubuntu/

In short **(UNVERIFIED, check against the codelab)**:

1. Install QEMU and libvirt on Ubuntu (the codelab gives the exact `apt`
   command).
2. Download and install the **QNX Software Center** from your myQNX account.
3. In the Software Center, install **QNX SDP 8.0** (default folder `~/qnx800`).
4. Install the package `com.qnx.qnx800.quickstart.qemu`. It lands in
   `~/qnx800/images/qemu`.
5. Unpack it:
   ```bash
   cd ~/qnx800/images/qemu
   ./unpack_qemu_image.sh
   ```

Expected: no errors, and the `qemu` folder now contains the image files.

## Step 3. Start the QNX VM

```bash
source ~/qnx800/qnxsdp-env.sh
cd ~/qnx800/images/qemu          # or the folder the unpack step told you
mkqnximage --run
```

Expected: QNX boot messages, then a login prompt (and possibly a desktop
window). Log in on the console as **root**, password **root**.

In a **second host terminal**, get the VM's IP address:

```bash
source ~/qnx800/qnxsdp-env.sh
cd ~/qnx800/images/qemu
VM_IP=$(mkqnximage --getip); echo $VM_IP
```

Expected: something like `192.168.122.42`. The VM is on a bridged network
(`virbr0`), so your host talks to it directly at this address. There is no
`localhost` port forwarding.

Check you can log in over ssh (password **qnxuser**):

```bash
ssh qnxuser@$VM_IP
uname -a
exit
```

Expected: `QNX ... 8.0.0 ... x86pc x86_64` (exact text may differ).

To stop the VM later: `mkqnximage --stop`, or press Ctrl+A then x in the
console.

## Step 4. Get BrakeLab onto the host and try the Linux build (optional, 5 min)

```bash
cd ~
git clone <your BrakeLab repo URL> brakelab      # or unzip the project here
cd brakelab
make test
```

Expected (last lines): `13 passed, 0 failed`, `SMOKE PASS`, `DASH E2E PASS`.
This proves the logic works on Linux before QNX gets involved.

## Step 5. Copy BrakeLab to the VM

From the `brakelab` folder on the host:

```bash
scripts/deploy_to_vm.sh $VM_IP
```

Type the password `qnxuser` when asked. Expected: `Done. Next steps ...` and
the host's bridge IP printed at the end (write it down, usually
`192.168.122.1`).

## Step 6. Build for QNX

You have two choices. **Path A is easier.**

### Path A: build on the VM itself (recommended)

The QNX 8.0 quick start image includes compilers (the QNX Developer Desktop
ships gcc, clang and make).

```bash
ssh qnxuser@$VM_IP
cd ~/brakelab
which cc gcc clang make         # see which compilers exist
make qnx-native                 # uses 'cc'
# if that says cc is missing:  make qnx-native QNCC=gcc   (or QNCC=clang)
```

Expected: a list of compile commands, then
`QNX binaries in build/qnx/. Next: sh scripts/qnx_smoke_test.sh`.
**(UNVERIFIED: first real compile of this code on QNX.)** If you see errors,
copy all of them and send them back.

### Path B: cross-compile on the host with qcc

```bash
source ~/qnx800/qnxsdp-env.sh
cd ~/brakelab
make qnx                        # qcc -Vgcc_ntox86_64 ...
scripts/deploy_to_vm.sh $VM_IP  # copies build/qnx/ too
```

Expected: `QNX binaries in build/qnx/.` **(UNVERIFIED)**

## Step 7. Run the step-by-step smoke test (this also makes your evidence log)

On the VM (over ssh):

```bash
cd ~/brakelab
sudo sh scripts/qnx_smoke_test.sh
```

`sudo` asks for the qnxuser password (`qnxuser`). Root is needed because
plantd creates `/dev/brakelab/plant` and the supervisor uses priority 70.

What you should see, step by step (each step ends in PASS or FAIL):

| Step | What it checks | You should see |
|---|---|---|
| 1 | `uname -a`, `id`, compilers | `QNX ... 8.0.0`, `uid=0(root)` |
| 2 | binaries exist | plantd absd telemd ctl supervisord hogd brakesim |
| 3 | `brakesim` offline table | dry about 46 m with ABS vs 55 m without |
| 4 | `cat /dev/brakelab/plant` | `t=... v=0.00 wheel_v=0.00 ... stopped=1 stop_dist=-1.00` |
| 5 | `pidin` | plantd prio `60f`, absd prio `50f`, states RECEIVE or REPLY |
| 6 | `ctl run dry 100` | `stop_distance=` about 46 m, `abs=ON` |
| 7 | `slog2info -b absd` | `absd up: prio 50, period 5000 us` |
| 8 | kill absd, stop again | `abs=OFF/LOST (fail-safe raw pedal)`, about 55 m |
| 9 | supervisor restart | `absd (pid N) died (signal 9), restarting` |
| 10 | telemetry CSV | more than 50 lines in `/tmp/brakelab.csv` |
| 11 | evidence snapshot | `pidin` and `slog2info` lines for our processes |

At the end: `SUMMARY: 11 passed, 0 failed` and the whole output is saved in
`docs/qnx_session.log` on the VM. Simulated distances on QNX may differ by a
few tenths of a metre from Linux.

For the hackathon to accept QNX use, `docs/qnx_session.log` must contain real
output from the VM. Do not edit it by hand.

## Step 8. Start the live dashboard on the host (optional but great for the video)

On the **host**, in the brakelab folder:

```bash
python3 host/dash_server.py
```

Expected:
```
[dash] waiting for telemd on tcp 0.0.0.0:5555
[dash] dashboard at http://localhost:8080/  (Ctrl+C to stop)
```

Open http://localhost:8080 in a browser on the host. It says
"waiting for telemd" until the VM connects.

Find the host's IP on the VM bridge (the deploy script printed it):

```bash
ip -4 addr show virbr0        # look for inet 192.168.122.1/24
```

If Ubuntu's firewall is on, allow the port: `sudo ufw allow 5555/tcp`.

## Step 9. Run the three demos

On the VM, in `~/brakelab`. Replace `192.168.122.1` with your host bridge IP.
Leave out `DASH_HOST=...` if you are not using the dashboard.

### Demo 1: ABS vs no ABS (about 2 minutes)

```bash
sudo DASH_HOST=192.168.122.1 sh scripts/run_demo.sh abs
```

Expected: three stops with ABS (`abs=ON`), then the controller is killed and
three more stops without it (`abs=OFF/LOST`), then a table like this (numbers
from the Linux build):

```
road  | with ABS   | ABS lost       | ABS saves
dry   |     46.0 m |         55.3 m | 9.3 m
wet   |     77.7 m |         97.4 m | 19.7 m
ice   |    249.9 m |        316.6 m | 66.7 m
```

The dashboard shows wheel speed dipping and recovering under ABS (slip
staying near the green 0.10 to 0.20 band), and a red "ABS lost" area with the
wheel locked at 0 km/h when the controller is gone.

### Demo 2: kill -9 recovery (about 1 minute)

```bash
sudo DASH_HOST=192.168.122.1 sh scripts/run_demo.sh kill
```

Expected:
- `pidin` list with supervisord, plantd, absd, telemd.
- `kill -9 <pid> sent` one second into a wet stop.
- `RESULT ... abs=ON (brief fail-safe blips) failsafe_samples=3/...` or similar:
  the car kept braking safely during the gap.
- `absd pid is now N (was M)` and the slog2 line
  `absd (pid M) died (signal 9), restarting`.
- Then a frozen absd (SIGSTOP) is replaced:
  `absd (pid N) missed heartbeats, killing and restarting`.

### Demo 3: priorities and the CPU hog (about 1 minute)

```bash
sudo DASH_HOST=192.168.122.1 sh scripts/run_demo.sh hog
```

The script re-runs itself with `on -p 62` so it can always get the CPU back.
It starts `hogd` with one busy thread per CPU at priority 55, above absd (50).

Expected:
- Baseline stop: `abs=ON`, about 46 m.
- With the hog above absd: absd starves, so expect `abs=OFF/LOST` or many
  `failsafe_samples`, `ctrl_misses` climbing, and a longer stop.
- After `on -p 58 absd` (absd now above the hog): `abs=ON` and about 46 m
  again, even though the hog is still running.
- Over ssh the screen may freeze for about 8 seconds while the hog runs. That
  is expected: the hog outranks sshd. Output appears when it ends.

**(UNVERIFIED)** How strong the effect is depends on how QEMU schedules the
VM's CPUs. If the hog makes no difference, try `HOG_SECS=12` or run the demo
from the QEMU console window instead of ssh. Describe timing only as
"in a VM".

## Step 10. Save the evidence log and bring it to the host

Add the demo output to the log on the VM:

```bash
sudo sh scripts/run_demo.sh all 2>&1 | tee -a docs/qnx_session.log
```

Then on the **host**:

```bash
scp qnxuser@$VM_IP:brakelab/docs/qnx_session.log docs/qnx_session.log
git add docs/qnx_session.log && git commit -m "Add real QNX session log" && git push
```

Check the file starts with the `uname -a` line showing QNX and includes
`pidin` and `slog2info` output.

---

## Troubleshooting

| Problem | Try this |
|---|---|
| `mkqnximage: command not found` | Run `source ~/qnx800/qnxsdp-env.sh` in that terminal first. |
| VM does not boot / KVM error | Turn on virtualization (VT-x/AMD-V) in the BIOS; check `kvm-ok`; make sure QEMU and libvirt are installed. |
| `mkqnximage --getip` waits forever | The VM is not up or the `virbr0` bridge is missing. Check `ip addr show virbr0`. Restart libvirt: `sudo systemctl restart libvirtd`. |
| `ssh` refused or wrong password | Use the QEMU console window instead, login `root` / `root`. Users: `qnxuser`/`qnxuser`, `root`/`root`. |
| `deploy_to_vm.sh` tar error | It falls back to `scp -r` automatically. You can also run `scp -r ~/brakelab qnxuser@$VM_IP:` by hand. |
| `make qnx-native`: cc not found | `which gcc clang`; then `make qnx-native QNCC=gcc` or `QNCC=clang`. |
| `make qnx-native`: does not define `__QNX__` | You are probably not on the VM, or the compiler is not the QNX one. Run it inside the VM. |
| Compile error mentioning `slog2`, `devctl`, `iofunc` or `_IO_` | Copy the full error and send it back. These are the parts never compiled before. |
| Link error `cannot find -lsocket` | Edit the Makefile line `QLIBS = -lm -lslog2 -lsocket` and remove `-lsocket`. |
| `resmgr_attach (are you root?)` | Run with `sudo`. |
| `could not set priority 70` | Run with `sudo`. Priorities 64 and above are privileged on QNX. |
| `slog2_register failed (is slogger2 running?)` | Logs still go to the screen. Check `pidin | grep slogger2`. The slog2 step in the smoke test will FAIL, everything else still works. |
| `ctl: plant not running` | Start plantd first, or use the scripts which do it for you. |
| Stops show `abs=OFF/LOST` even with absd running | The VM may be too slow or overloaded. Close other programs, check `hogs` or `pidin`, and make sure no old `hogd` is running (`sudo slay -f hogd`). |
| Leftover processes from a failed run | `sudo slay -f supervisord plantd absd telemd hogd` |
| Dashboard says "waiting for telemd" | Wrong `DASH_HOST`: use the host's `virbr0` IP (not `localhost`). Check `sudo ufw allow 5555/tcp`. From the VM, `ping 192.168.122.1`. |
| Dashboard page does not open | Make sure `python3 host/dash_server.py` is still running on the host and open http://localhost:8080 on the host. |
| Screen freezes during the hog demo | Expected, it ends after `HOG_SECS` (default 8 s). |

Still stuck? The QNX Discord (https://discord.gg/Jj4EkkrFTT) is listed on
the hackathon resources page.
