# BrakeLab build.
#   make linux   build with gcc for this Linux box (development stand-ins)
#   make test    unit tests + multi-process smoke test + dashboard end-to-end test on Linux
#   make dash    start the host dashboard server (http://localhost:8080)
#   make demo    offline ABS comparison table + plot data
#   make qnx     cross-compile for QNX 8.0 x86_64 (QEMU). Needs the SDP:
#                source ~/qnx800/qnxsdp-env.sh first.
#   make qnx-native  build directly on the QNX 8.0 VM with its own gcc/clang
#   make qnx-syntax  check QNX files on Linux against fake headers (typos only)
#
# Every source file is compiled for both targets. Files in src/qnx/ are
# wrapped in #ifdef __QNX__, files in src/posix/ in #ifndef __QNX__, so the
# compiler itself picks the right platform layer.

CORE  = src/core/vehicle_model.c src/core/abs_ctrl.c src/core/metrics.c src/core/plant.c src/core/sim.c
PLAT  = src/platform/rtprio.c \
        src/qnx/device_qnx.c src/qnx/timer_qnx.c src/qnx/log_slog2.c src/qnx/ipc_qnx.c \
        src/posix/device_posix.c src/posix/timer_posix.c src/posix/log_posix.c src/posix/ipc_posix.c
PLANTD = src/qnx/plant_resmgr.c src/posix/plantd_posix.c
APPS  = brakesim plantd absd telemd ctl supervisord hogd

CFLAGS_COMMON = -O2 -Wall -Wextra -std=gnu11

# ---- Linux ----
LBIN = build/linux
linux: $(addprefix $(LBIN)/,$(APPS))

$(LBIN):
	mkdir -p $@

$(LBIN)/brakesim: src/app/brakesim.c $(CORE) | $(LBIN)
	gcc $(CFLAGS_COMMON) -o $@ $^ -lm
$(LBIN)/plantd: $(PLANTD) $(CORE) $(PLAT) | $(LBIN)
	gcc $(CFLAGS_COMMON) -o $@ $^ -lm -lpthread
$(LBIN)/absd $(LBIN)/telemd $(LBIN)/ctl $(LBIN)/supervisord $(LBIN)/hogd: $(LBIN)/%: src/app/%.c $(CORE) $(PLAT) | $(LBIN)
	gcc $(CFLAGS_COMMON) -o $@ $^ -lm -lpthread

# ---- QNX 8.0 ----
# Path A (simplest): build ON the QNX VM itself. The QNX 8.0 quick start
#   image ships gcc/clang and make (QNX Developer Desktop). Run on the VM:
#       make qnx-native            (or: make qnx-native QNCC=clang)
# Path B: cross-compile on the Ubuntu host with the SDP:
#       source ~/qnx800/qnxsdp-env.sh && make qnx
# Both put binaries in build/qnx/. Libraries: -lslog2 (slog2 docs) and
# -lsocket (QNX 8.0 io-sock: "link against the libsocket.so shared library").
QBIN = build/qnx
QCC ?= qcc
QVARIANT ?= gcc_ntox86_64
QNCC ?= cc
QLIBS = -lm -lslog2 -lsocket

define QNX_BUILD
	mkdir -p $(QBIN)
	$(1) $(CFLAGS_COMMON) -o $(QBIN)/brakesim src/app/brakesim.c $(CORE) -lm
	$(1) $(CFLAGS_COMMON) -o $(QBIN)/plantd $(PLANTD) $(CORE) $(PLAT) $(QLIBS)
	for a in absd telemd ctl supervisord hogd; do \
	  $(1) $(CFLAGS_COMMON) -o $(QBIN)/$$a src/app/$$a.c $(CORE) $(PLAT) $(QLIBS) || exit 1; \
	done
endef

qnx:
	@command -v $(QCC) >/dev/null || { echo "qcc not found: run 'source ~/qnx800/qnxsdp-env.sh' first"; exit 1; }
	$(call QNX_BUILD,$(QCC) -V$(QVARIANT))
	@echo "QNX binaries in $(QBIN)/. Copy to the VM with scripts/deploy_to_vm.sh"

qnx-native:
	@uname -s | grep -qi qnx || { echo "qnx-native must run ON the QNX VM (uname says $$(uname -s))"; exit 1; }
	@echo | $(QNCC) -dM -E - | grep -q __QNX__ || { echo "$(QNCC) does not define __QNX__; try QNCC=gcc or QNCC=clang"; exit 1; }
	$(call QNX_BUILD,$(QNCC))
	@echo "QNX binaries in $(QBIN)/. Next: sh scripts/qnx_smoke_test.sh"

qnx-syntax:
	for f in src/qnx/*.c $(CORE) src/platform/rtprio.c src/app/*.c; do \
	  gcc -fsyntax-only -std=gnu11 -Wall -D__QNX__ -Itools/qnx_stub_include $$f || exit 1; done
	@echo "QNX sources pass syntax check against fake headers (real qcc build still required)"

# ---- tests ----
$(LBIN)/test_vehicle: tests/test_vehicle.c $(CORE) | $(LBIN)
	gcc $(CFLAGS_COMMON) -o $@ $^ -lm
$(LBIN)/test_abs: tests/test_abs.c $(CORE) | $(LBIN)
	gcc $(CFLAGS_COMMON) -o $@ $^ -lm

test: linux $(LBIN)/test_vehicle $(LBIN)/test_abs qnx-syntax
	$(LBIN)/test_vehicle
	$(LBIN)/test_abs
	bash scripts/linux_smoke.sh
	bash scripts/dash_e2e_test.sh

demo: linux
	mkdir -p build/out
	$(LBIN)/brakesim 100 build/out
	-python3 host/plot_run.py build/out

dash:
	python3 host/dash_server.py

clean:
	rm -rf build

.PHONY: linux qnx qnx-native qnx-syntax test demo dash clean
