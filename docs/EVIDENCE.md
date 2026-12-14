# Evidence of QNX use

This page maps each QNX-specific idea in BrakeLab to the exact code that uses
it and to the output that proves it ran. Judges: start with
`docs/qnx_session.log` (real terminal output captured on the QNX 8.0 VM by
`scripts/qnx_smoke_test.sh`).

> Status at the time of writing: the QNX code has been syntax-checked on Linux
> against stand-in headers only. The "Proof on the VM" column describes what
> the session log and video must show once BrakeLab is built and run on the
> QNX 8.0 VM. If `docs/qnx_session.log` is empty, that run has not happened yet.

## QNX features used

| QNX feature | Where in the code | Proof on the VM |
|---|---|---|
| **Resource manager** owning `/dev/brakelab/plant` | `src/qnx/plant_resmgr.c`: `main()` (`dispatch_create`, `iofunc_func_init`, `iofunc_attr_init`, `resmgr_attach`) | `ls -l /dev/brakelab/` and `cat /dev/brakelab/plant` in the session log (smoke test step 4) |
| Custom `read()` handler (so `cat` works) | `src/qnx/plant_resmgr.c`: `io_read()` (`iofunc_read_verify`, `SETIOV`, `_IO_SET_READ_NBYTES`, `_RESMGR_NPARTS`) | `cat /dev/brakelab/plant` prints one state line |
| Custom `devctl()` commands (binary control API) | `src/qnx/plant_devctl.h` (`__DIOF` / `__DIOT` command numbers), `src/qnx/plant_resmgr.c`: `io_devctl()` (`iofunc_devctl_default`, `_RESMGR_PTR`), client `src/qnx/device_qnx.c`: `plant_cmd()` (`devctl()`) | `ctl run dry 100` result lines; `pidin` shows absd REPLY-blocked on plantd |
| **Message passing** (devctl is a `MsgSend()` under the hood) with priority inheritance | `src/qnx/device_qnx.c` (header comment), `src/app/absd.c` main loop | `pidin` thread states SEND / REPLY / RECEIVE |
| **Timer pulses** for the 200 Hz control loop | `src/qnx/timer_qnx.c`: `ticker_start()` (`ChannelCreate(_NTO_CHF_PRIVATE)`, `ConnectAttach`, `SIGEV_PULSE_INIT`, `timer_create`, `timer_settime`), `ticker_wait()` (`MsgReceive`, rcvid 0 = pulse) | `slog2info -b absd`: `loop avg 5.0x ms ... deadline misses N` |
| Timer pulse into a dispatch loop (1 kHz physics) | `src/qnx/plant_resmgr.c`: `main()` (`pulse_attach`, `message_connect`, `SIGEV_PULSE_INIT`, `timer_create`, `dispatch_block` / `dispatch_handler`), `on_tick()` | `plantd up: /dev/brakelab/plant, prio 60, physics 1 kHz` in slog2 |
| **Named channel + pulses** for heartbeats | `src/qnx/ipc_qnx.c`: `hb_server_open()` (`name_attach`), `hb_client_open()` (`name_open`), `hb_beat()` (`MsgSendPulse`), `hb_server_wait()` (`TimerTimeout` + `MsgReceive`, handles `_IO_CONNECT` and `_PULSE_CODE_DISCONNECT`) | `ls /dev/name/local/brakelab/` shows `supervisor`; SIGSTOP demo logs `missed heartbeats, killing and restarting` |
| **Fault isolation / restart** (microkernel idea) | `src/app/supervisord.c`: `start()` (`posix_spawn`), `main()` loop (`waitpid`, heartbeat timeout, `kill`) | Demo 2: `absd (pid N) died (signal 9), restarting`, new pid in `pidin` |
| **slog2** system logging | `src/qnx/log_slog2.c`: `log_open()` (`slog2_register`), `log_msg()` (`slog2c`); header `<sys/slog2.h>` | `slog2info -b absd`, `slog2info -b supervisord` output in the session log |
| **SCHED_FIFO priorities** and `on -p` | `src/platform/rtprio.c`: `set_my_priority()` (`pthread_setschedparam`), `src/app/absd.c` (inherits priority when started with `on -p 58`), `src/app/hogd.c` | Demo 3: with hog at 55 absd at 50 misses deadlines; after `on -p 58 absd` it does not. `pidin` shows `50f` / `58f` |
| QNX utilities in the demo | `scripts/run_demo.sh`, `scripts/qnx_smoke_test.sh`: `pidin`, `slay`, `on`, `slog2info` | Session log and video |
| Networking via io-sock | `src/app/telemd.c`: `tcp_connect()` (BSD sockets, linked with `-lsocket`) | Dashboard receives data from the VM over the `virbr0` bridge |
| **Builds for QNX 8.0** | `Makefile`: `qnx` target (`qcc -Vgcc_ntox86_64`, `-lslog2 -lsocket`) and `qnx-native` target (gcc/clang on the VM) | `make qnx-native` output and `gcc --version` / `uname -a` in the session log |

## Video timestamps (fill in after recording)

| Moment | Time in video |
|---|---|
| QNX terminal, `uname -a` | 0:00 to 0:20 |
| `cat /dev/brakelab/plant` | |
| Demo 1 table, ABS vs no ABS | |
| Demo 2 kill -9 and restart, slog2info | |
| Demo 3 hog and `on -p 58` | |

## Every QNX API, with the doc page it was checked against

Each file in `src/qnx/` has a header comment listing the QNX 8.0 doc pages it
follows. Summary (base URL `https://www.qnx.com/developers/docs/8.0/`):

| API | Doc page | File |
|---|---|---|
| `slog2_register`, `slog2c` | `com.qnx.doc.neutrino.lib_ref/topic/s/slog2_register.html`, `.../s/slog2c.html` | log_slog2.c |
| `ChannelCreate` (`_NTO_CHF_PRIVATE`) | `.../c/channelcreate.html` | timer_qnx.c |
| `timer_create` with `SIGEV_PULSE` (no `MsgRegisterEvent` needed) | `.../t/timer_create.html` | timer_qnx.c, plant_resmgr.c |
| `MsgReceive` returns `rcvid_t`, 0 = pulse | `.../m/msgreceive.html` | timer_qnx.c, ipc_qnx.c |
| `MsgSendPulse` (priority -1 = caller's) | `.../m/msgsendpulse.html` | ipc_qnx.c |
| `name_attach` / `name_open` | `.../n/name_attach.html` | ipc_qnx.c |
| `TimerTimeout` | `.../t/timertimeout.html` | ipc_qnx.c |
| io_read pattern | `com.qnx.doc.neutrino.resmgr/topic/read_write_Sample_IO_READ.html` | plant_resmgr.c |
| io_devctl pattern and length checks | `com.qnx.doc.neutrino.resmgr/topic/messages_Sample_IO_DEVCTL.html`, `com.qnx.doc.neutrino.getting_started/topic/s1_resmgr_io_devctl.html` | plant_resmgr.c |
| `devctl` client | `.../d/devctl.html` | device_qnx.c |
| `-lsocket` for io-sock | `com.qnx.doc.qnxsdp.migration/topic/migrate_app.html` | Makefile, telemd.c |
| `on`, `slay`, `pidin`, `slog2info` | `com.qnx.doc.neutrino.utilities/topic/o/on.html`, `.../s/slay.html`, `.../p/pidin.html`, `.../s/slog2info.html` | scripts |
