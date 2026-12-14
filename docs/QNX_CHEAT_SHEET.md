# BrakeLab QNX 8.0 Command Cheat Sheet

Quick reference of the QNX 8.0 and BrakeLab commands used in this project, pulled from `Makefile`, `docs/RUN_ON_QNX.md`, `scripts/deploy_to_vm.sh`, and `scripts/qnx_smoke_test.sh`.

---

## 1. Host & QEMU VM Management (Ubuntu Host)

```bash
# Load QNX SDP 8.0 environment
source ~/qnx800/qnxsdp-env.sh

# Start the QNX 8.0 QEMU VM (from ~/qnx800/images/qemu)
mkqnximage --run

# Get the VM's IP address (on virbr0)
VM_IP=$(mkqnximage --getip); echo $VM_IP

# Stop the VM
mkqnximage --stop

# SSH into the VM (password: qnxuser; console root/root)
ssh qnxuser@$VM_IP
```

---

## 2. Build & Deploy

```bash
# Syntax-check QNX sources on Linux using stub headers
make qnx-syntax

# Cross-compile for QNX 8.0 x86_64 on the host (outputs to build/qnx/)
source ~/qnx800/qnxsdp-env.sh && make qnx

# Deploy source, scripts, and build/qnx/ (if present) to ~/brakelab on the VM
scripts/deploy_to_vm.sh $VM_IP

# Build natively ON the QNX VM (outputs to build/qnx/)
make qnx-native
make qnx-native QNCC=gcc      # or QNCC=clang if cc is missing
```

---

## 3. Smoke Test, Demos & Dashboard

```bash
# Run the full 11-step QNX smoke test on the VM (saves log to docs/qnx_session.log)
sudo sh scripts/qnx_smoke_test.sh
PAUSE=1 sudo sh scripts/qnx_smoke_test.sh   # pause after each step

# Start the live dashboard on the host (http://localhost:8080, TCP port 5555)
python3 host/dash_server.py

# Run demos on the VM (replace 192.168.122.1 with host virbr0 IP, or omit DASH_HOST)
sudo DASH_HOST=192.168.122.1 sh scripts/run_demo.sh abs    # Demo 1: ABS vs no ABS
sudo DASH_HOST=192.168.122.1 sh scripts/run_demo.sh kill   # Demo 2: kill -9 & SIGSTOP recovery
sudo DASH_HOST=192.168.122.1 sh scripts/run_demo.sh hog    # Demo 3: priorities & CPU hog
sudo sh scripts/run_demo.sh all 2>&1 | tee -a docs/qnx_session.log
```

---

## 4. BrakeLab Binaries (`build/qnx/`)

```bash
# Offline physics comparison table (no IPC)
build/qnx/brakesim 100 /tmp

# Start plant resource manager at /dev/brakelab/plant (priority 60, needs root)
sudo build/qnx/plantd -p 60 &

# Start 200 Hz ABS controller (priority 50)
sudo build/qnx/absd -p 50 &

# Start supervisor (manages plantd, absd, telemd; priority 70, needs root)
sudo build/qnx/supervisord build/qnx &

# Run a simulated stop or read plant state
build/qnx/ctl run dry 100
build/qnx/ctl run wet 80
build/qnx/ctl read
```

---

## 5. QNX System & Debugging Commands (On VM)

```bash
# Verify QNX version and user
uname -a
id

# Check running processes, priorities, and states (RECEIVE / REPLY)
pidin | awk 'NR==1 || /plantd|absd|telemd|supervisord/'
pidin info | head -4
pidin | grep -i slogger2

# Check QNX system logs (slog2)
slog2info -b absd
slog2info -b supervisord

# Inspect QNX resource manager & name_attach() paths
ls -l /dev/brakelab/                    # plant device
cat /dev/brakelab/plant                 # read current plant state
ls /dev/name/local/brakelab/            # supervisor heartbeat channel

# Change priority of a running process (e.g. boost absd above hogd)
sudo on -p 58 absd

# Kill processes by name (QNX equivalent of pkill)
sudo slay -f supervisord plantd absd telemd hogd
sudo slay -s KILL -f absd

# Check CPU hogs
hogs
```
