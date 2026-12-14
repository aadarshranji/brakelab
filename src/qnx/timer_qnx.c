/* timer_qnx.c - periodic tick via timer PULSES (the QNX real-time loop idiom).
 *
 * 1. ChannelCreate(): a mailbox owned by this process.
 * 2. ConnectAttach(): a connection to our own mailbox.
 * 3. timer_create() with SIGEV_PULSE_INIT: the KERNEL sends a pulse to that
 *    connection every period. A pulse is a tiny message (code + value) that
 *    never blocks the sender.
 * 4. MsgReceive() blocks until the pulse arrives. The thread uses no CPU
 *    while waiting, and wakes at the pulse's priority.
 *
 * QNX 8.0 doc pages (base https://www.qnx.com/developers/docs/8.0/
 * com.qnx.doc.neutrino.lib_ref/topic/...):
 *   c/channelcreate.html  _NTO_CHF_PRIVATE = other processes cannot attach;
 *                         a public channel (no flag) needs the
 *                         PROCMGR_AID_PUBLIC_CHANNEL ability, so we ask for
 *                         a private one and fall back to public (root has it).
 *   c/connectattach.html  ConnectAttach(0, 0, chid, _NTO_SIDE_CHANNEL, 0):
 *                         nd 0 = this node, pid 0 = this process.
 *   t/timer_create.html   SIGEV_PULSE is a recommended event type, and the
 *                         page says the event "doesn't need to be
 *                         registered" (no MsgRegisterEvent needed).
 *   s/sigev_pulse_init.html  SIGEV_PULSE_INIT(event, coid, priority, code, value)
 *   m/msgreceive.html     returns 0 when a pulse was received.
 *   t/timer_settime.html  periodic timer via it_interval.
 */
#ifdef __QNX__
#include <errno.h>
#include <stdlib.h>
#include <time.h>
#include <signal.h>
#include <sys/neutrino.h>
#include "../platform/timer.h"

#define TICK_CODE (_PULSE_CODE_MINAVAIL + 1)

struct ticker { int chid; int coid; timer_t tid; };

ticker_t *ticker_start(long period_us, int prio)
{
    ticker_t *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    t->chid = ChannelCreate(_NTO_CHF_PRIVATE);   /* only we connect to it */
    if (t->chid == -1) t->chid = ChannelCreate(0);
    if (t->chid == -1) { free(t); return NULL; }
    t->coid = ConnectAttach(0, 0, t->chid, _NTO_SIDE_CHANNEL, 0);
    if (t->coid == -1) { free(t); return NULL; }

    struct sigevent ev;
    SIGEV_PULSE_INIT(&ev, t->coid, prio > 0 ? prio : SIGEV_PULSE_PRIO_INHERIT, TICK_CODE, 0);
    if (timer_create(CLOCK_MONOTONIC, &ev, &t->tid) == -1) { free(t); return NULL; }

    struct itimerspec its;
    its.it_value.tv_sec = period_us / 1000000;
    its.it_value.tv_nsec = (period_us % 1000000) * 1000;
    its.it_interval = its.it_value;
    if (timer_settime(t->tid, 0, &its, NULL) == -1) { free(t); return NULL; }
    return t;
}

int ticker_wait(ticker_t *t)
{
    union { struct _pulse pulse; char raw[256]; } msg;
    for (;;) {
        rcvid_t rcvid = MsgReceive(t->chid, &msg, sizeof msg, NULL);
        if (rcvid == -1) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (rcvid == 0 && msg.pulse.code == TICK_CODE) return 0;  /* rcvid 0 = pulse */
        if (rcvid > 0) MsgError(rcvid, ENOSYS);   /* nobody should message us */
    }
}

/* clock_gettime(CLOCK_MONOTONIC): POSIX, lib_ref c/clock_gettime.html */
double mono_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}
#endif
