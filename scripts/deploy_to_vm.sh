#!/usr/bin/env bash
# deploy_to_vm.sh - copy BrakeLab to the QNX 8.0 QEMU VM. Run on the HOST.
#
# Usage:
#   scripts/deploy_to_vm.sh                 # VM IP from `mkqnximage --getip`
#   scripts/deploy_to_vm.sh 192.168.122.42  # or give the IP yourself
#   VM_USER=root scripts/deploy_to_vm.sh    # log in as root instead of qnxuser
#
# What it copies to ~/brakelab on the VM (/data/home/qnxuser/brakelab):
#   - the source, Makefile and scripts (so you can `make qnx-native` ON the VM)
#   - build/qnx/ if you already cross-compiled with `make qnx` on this host
# Login facts (QNX quick start image docs): user qnxuser, password qnxuser;
# console root/root. You will be asked for the password once or twice.
# UNVERIFIED: written without access to a QNX VM.
set -euo pipefail
cd "$(dirname "$0")/.."

VM_USER=${VM_USER:-qnxuser}
VM_IP=${1:-${VM_IP:-}}
if [ -z "$VM_IP" ]; then
  if command -v mkqnximage >/dev/null; then
    echo "Asking mkqnximage for the VM IP (waits until the VM is up)..."
    VM_IP=$(mkqnximage --getip | tail -1 | tr -d '[:space:]')
  else
    echo "No VM IP given and mkqnximage not found."
    echo "Either: source ~/qnx800/qnxsdp-env.sh and cd to your qemu folder,"
    echo "or run: scripts/deploy_to_vm.sh <VM_IP>   (run 'ifconfig' in the VM to see it)"
    exit 1
  fi
fi
[ -n "$VM_IP" ] || { echo "Could not find the VM IP"; exit 1; }

DEST=brakelab   # relative to the login user's home directory
echo "Deploying to $VM_USER@$VM_IP:~/$DEST"

STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$STAGE/brakelab"
cp -r Makefile src scripts tools "$STAGE/brakelab/"
[ -d build/qnx ] && { mkdir -p "$STAGE/brakelab/build"; cp -r build/qnx "$STAGE/brakelab/build/"; echo "  including cross-compiled build/qnx/"; }

# One tar stream over ssh = one password prompt. Falls back to scp -r.
if tar -C "$STAGE" -cf - brakelab | ssh "$VM_USER@$VM_IP" "mkdir -p ~/$DEST && tar -C ~ -xf -"; then
  :
else
  echo "tar over ssh failed, trying scp -r ..."
  scp -r "$STAGE/brakelab" "$VM_USER@$VM_IP:~/"
fi

HOST_IP=$(ip -4 addr show virbr0 2>/dev/null | awk '/inet /{print $2}' | cut -d/ -f1 || true)
echo
echo "Done. Next steps (see docs/RUN_ON_QNX.md):"
echo "  ssh $VM_USER@$VM_IP"
echo "  cd ~/$DEST"
[ -d build/qnx ] || echo "  make qnx-native        # build on the VM (or QNCC=clang)"
echo "  sudo sh scripts/qnx_smoke_test.sh"
echo
echo "Dashboard: run 'python3 host/dash_server.py' on THIS host, then on the VM use"
echo "  DASH_HOST=${HOST_IP:-<host IP on virbr0, usually 192.168.122.1>}"
