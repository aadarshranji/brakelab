/* ipc_qnx.c - heartbeat pulses using QNX names.
 * name_attach("brakelab/supervisor") creates /dev/name/local/brakelab/supervisor
 * and a channel. Workers call name_open() to get a connection, then
 * MsgSendPulse(), which queues a pulse and returns immediately.
 *
 * QNX 8.0 doc pages (base https://www.qnx.com/developers/docs/8.0/
 * com.qnx.doc.neutrino.lib_ref/topic/...):
 *   n/name_attach.html  name_attach(dpp, path, flags). With dpp == NULL the
 *       channel gets _NTO_CHF_DISCONNECT and _NTO_CHF_UNBLOCK, so the server
 *       must handle _PULSE_CODE_DISCONNECT (ConnectDetach(scoid)) and
 *       _PULSE_CODE_UNBLOCK; message types up to _IO_MAX get
 *       MsgError(ENOSYS). name_attach_t.chid is the channel for MsgReceive().
 *       A public channel needs PROCMGR_AID_PUBLIC_CHANNEL (run as root).
 *   n/name_open.html    returns a connection id (coid) or -1. name_open()
 *       sends an _IO_CONNECT message first, which the server answers with
 *       MsgReply(EOK) (pattern from the classic name_attach() example).
 *   m/msgsendpulse.html MsgSendPulse(coid, priority, code, value); priority
 *       -1 means "the priority of the calling thread"; user codes must be
 *       in _PULSE_CODE_MINAVAIL.._PULSE_CODE_MAXAVAIL.
 *   t/timertimeout.html TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_RECEIVE,
 *       NULL, &ns, NULL): relative timeout in ns for the next MsgReceive();
 *       notify NULL = SIGEV_UNBLOCK, the call then fails with ETIMEDOUT.
 *   m/msgreceive.html   returns rcvid_t; 0 = pulse, >0 = message, -1 = error.
 */
#ifdef __QNX__
#include <errno.h>
#include <stdlib.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <sys/iofunc.h>
#include "../platform/ipc.h"

struct hb_server { name_attach_t *att; };

int hb_client_open(const char *name) { return name_open(name, 0); }

int hb_beat(int coid, int code, int value)
{
    return MsgSendPulse(coid, -1, _PULSE_CODE_MINAVAIL + code, value) == -1 ? -1 : 0;
}

hb_server_t *hb_server_open(const char *name)
{
    hb_server_t *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->att = name_attach(NULL, name, 0);
    if (!s->att) { free(s); return NULL; }
    return s;
}

int hb_server_wait(hb_server_t *s, int timeout_ms, int *code, int *value)
{
    union {
        struct _pulse pulse;
        uint16_t type;               /* first field of every QNX message */
        char raw[512];
    } msg;
    for (;;) {
        /* Arm a kernel timeout for the NEXT receive-blocked state only. */
        uint64_t ns = (uint64_t)timeout_ms * 1000000ull;
        TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_RECEIVE, NULL, &ns, NULL);
        rcvid_t rcvid = MsgReceive(s->att->chid, &msg, sizeof msg, NULL);
        if (rcvid == -1) return (errno == ETIMEDOUT || errno == EINTR) ? 0 : -1;
        if (rcvid == 0) {                                   /* a pulse */
            if (msg.pulse.code == _PULSE_CODE_DISCONNECT) { /* a client went away */
                ConnectDetach(msg.pulse.scoid);
                continue;
            }
            if (msg.pulse.code < _PULSE_CODE_MINAVAIL) continue;  /* other kernel pulses */
            *code = msg.pulse.code - _PULSE_CODE_MINAVAIL;
            *value = msg.pulse.value.sival_int;
            return 1;
        }
        /* name_open() sends an _IO_CONNECT message: accept it. */
        if (msg.type == _IO_CONNECT) MsgReply(rcvid, EOK, NULL, 0);
        else MsgError(rcvid, ENOSYS);
    }
}
#endif
