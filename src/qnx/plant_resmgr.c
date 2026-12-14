/* plant_resmgr.c - plantd on QNX: the vehicle plant as a RESOURCE MANAGER.
 *
 * What is a resource manager? A normal user-space process that "owns" a path
 * like /dev/brakelab/plant. When any program calls open()/read()/devctl()
 * on that path, the QNX C library turns the call into a MESSAGE sent to this
 * process. So `cat /dev/brakelab/plant` works with no special client code,
 * and if this process crashes, only it dies: the kernel and the other
 * processes keep running. That is the microkernel idea in one file.
 *
 * This process is single threaded. One dispatch loop handles both:
 *   - client messages (read, devctl), and
 *   - a 1 kHz timer PULSE that advances the physics.
 * Because only one thing runs at a time, no mutexes are needed.
 *
 * QNX 8.0 doc pages this file follows (base https://www.qnx.com/developers/docs/8.0/):
 *   Resource manager guide, com.qnx.doc.neutrino.resmgr:
 *     topic/read_write_Sample_IO_READ.html  io_read pattern: iofunc_read_verify(),
 *         reject xtype != _IO_XTYPE_NONE, SETIOV + _IO_SET_READ_NBYTES,
 *         return _RESMGR_NPARTS(n), advance ocb->offset.
 *     topic/messages_Sample_IO_DEVCTL.html  io_devctl pattern: call
 *         iofunc_devctl_default() first, switch on msg->i.dcmd, ENOSYS for
 *         unknown, memset(&msg->o), set ret_val/nbytes, return
 *         _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o) + nbytes).
 *     topic/messages_HANDLING_devctl.html  "nbytes ... is unreliable", so
 *         we check the received size ourselves (ctp->size).
 *   Getting Started, com.qnx.doc.neutrino.getting_started:
 *     topic/s1_resmgr_io_devctl.html  short messages: use ctp->size for the
 *         received length; reply must fit ctp->info.dstmsglen.
 *   C library reference, com.qnx.doc.neutrino.lib_ref/topic/...:
 *     d/dispatch_create.html, r/resmgr_attach.html, i/iofunc_func_init.html,
 *     i/iofunc_attr_init.html, p/pulse_attach.html, m/message_connect.html,
 *     d/dispatch_block.html, d/dispatch_handler.html,
 *     t/timer_create.html (SIGEV_PULSE ok, event "doesn't need to be registered").
 * resmgr_attach() on a path under /dev needs root (PROCMGR_AID_PATHSPACE).
 */
#ifdef __QNX__
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include "plant_devctl.h"
#include "../core/plant.h"
#include "../platform/log.h"
#include "../platform/rtprio.h"
#include "../platform/timer.h"
#include "../platform/device.h"

static plant_t g_plant;
static double  g_last_tick;
static resmgr_connect_funcs_t connect_funcs;
static resmgr_io_funcs_t      io_funcs;
static iofunc_attr_t          dev_attr;

/* Called for every timer pulse (1 kHz). Runs physics for the real time that
 * passed, so a late pulse does not slow the simulated car down. */
static int on_tick(message_context_t *ctp, int code, unsigned flags, void *handle)
{
    (void)ctp; (void)code; (void)flags; (void)handle;
    double now = mono_now();
    plant_advance(&g_plant, now - g_last_tick);
    g_last_tick = now;
    return 0;
}

/* read(): return one text line of state. Lets `cat /dev/brakelab/plant` work. */
static int io_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *ocb)
{
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK) return status;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) return ENOSYS;

    static char line[256];
    plant_state_t st;
    plant_get_state(&g_plant, &st);
    int len = plant_format_line(&st, line, sizeof line);

    /* ocb->offset remembers how far this open() has read. Return the line
     * once, then 0 bytes (end of file) so `cat` exits. */
    int remaining = len - (int)ocb->offset;
    if (remaining < 0) remaining = 0;
    int nbytes = remaining < (int)msg->i.nbytes ? remaining : (int)msg->i.nbytes;
    int nparts = 0;
    if (nbytes > 0) {
        SETIOV(ctp->iov, line + ocb->offset, nbytes);   /* line is static: still valid at reply time */
        ocb->offset += nbytes;
        nparts = 1;
    }
    _IO_SET_READ_NBYTES(ctp, nbytes);   /* becomes the client's read() return value */
    return _RESMGR_NPARTS(nparts);      /* library replies with ctp->iov */
}

/* devctl(): the binary control interface used by absd, telemd and ctl. */
static int io_devctl(resmgr_context_t *ctp, io_devctl_t *msg, RESMGR_OCB_T *ocb)
{
    int status = iofunc_devctl_default(ctp, msg, ocb);   /* standard dcmds */
    if (status != _RESMGR_DEFAULT) return status;

    /* Payload layout: request data follows the input header, reply data
     * follows the output header (same as the _DEVCTL_DATA() macro). */
    const char *in_data = (const char *)(&msg->i + 1);
    char *out_data = (char *)(&msg->o + 1);
    int nbytes = 0, cmd;
    double arg = 0;

    switch (msg->i.dcmd) {
    case DCMD_PLANT_GET_STATE:   cmd = PCMD_GET_STATE;   break;
    case DCMD_PLANT_SET_BRAKE:   cmd = PCMD_SET_BRAKE;   break;
    case DCMD_PLANT_SET_PEDAL:   cmd = PCMD_SET_PEDAL;   break;
    case DCMD_PLANT_SET_SURFACE: cmd = PCMD_SET_SURFACE; break;
    case DCMD_PLANT_RESET:       cmd = PCMD_RESET;       break;
    case DCMD_PLANT_SET_CTRL_INFO: cmd = PCMD_SET_CTRL_INFO; break;
    default: return ENOSYS;
    }
    if (cmd != PCMD_GET_STATE) {
        /* docs: do not trust msg->i.nbytes, check what really arrived */
        if (ctp->size < sizeof msg->i + sizeof arg) return EINVAL;
        memcpy(&arg, in_data, sizeof arg);
    } else if (ctp->info.dstmsglen < sizeof msg->o + sizeof(plant_state_t)) {
        return EINVAL;                 /* client's reply buffer too small */
    }

    plant_state_t st;
    if (plant_handle_cmd(&g_plant, cmd, arg, &st) != 0) return EINVAL;
    if (cmd == PCMD_GET_STATE) {
        memcpy(out_data, &st, sizeof st);
        nbytes = sizeof st;
    }
    memset(&msg->o, 0, sizeof msg->o);
    msg->o.ret_val = 0;
    msg->o.nbytes = nbytes;
    return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o + nbytes);
}

int main(int argc, char **argv)
{
    int prio = 60;
    for (int i = 1; i < argc - 1; i++)
        if (strcmp(argv[i], "-p") == 0) prio = atoi(argv[i + 1]);

    log_open("plantd");
    if (set_my_priority(prio) != 0) log_msg(LOG_LVL_WARN, "could not set priority %d", prio);
    plant_init(&g_plant);

    /* 1. A dispatch structure: QNX's generic "wait for messages" machinery. */
    dispatch_t *dpp = dispatch_create();
    if (!dpp) { perror("dispatch_create"); return 1; }

    /* 2. Fill the function tables with default handlers, then override the
     *    ones we care about. Defaults handle open/close/stat etc. for us. */
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs, _RESMGR_IO_NFUNCS, &io_funcs);
    io_funcs.read = io_read;
    io_funcs.devctl = io_devctl;
    iofunc_attr_init(&dev_attr, S_IFCHR | 0666, NULL, NULL);

    /* 3. Take ownership of the path. Needs root (PROCMGR_AID_PATHSPACE). */
    resmgr_attr_t rattr;
    memset(&rattr, 0, sizeof rattr);
    rattr.nparts_max = 1;
    rattr.msg_max_size = 2048;
    if (resmgr_attach(dpp, &rattr, PLANT_DEV_PATH, _FTYPE_ANY, 0,
                      &connect_funcs, &io_funcs, &dev_attr) == -1) {
        perror("resmgr_attach (are you root?)");
        return 1;
    }

    /* 4. The 1 kHz physics tick: ask dispatch for a pulse code and a
     *    connection to our own channel, then point a timer at it. */
    int code = pulse_attach(dpp, MSG_FLAG_ALLOC_PULSE, 0, on_tick, NULL);
    int coid = message_connect(dpp, MSG_FLAG_SIDE_CHANNEL);
    if (code == -1 || coid == -1) { perror("pulse_attach/message_connect"); return 1; }

    struct sigevent ev;
    SIGEV_PULSE_INIT(&ev, coid, prio, code, 0);
    /* timer_create docs (QNX 8.0): a timer's event "doesn't need to be
     * registered", so no MsgRegisterEvent() here. */
    timer_t tid;
    if (timer_create(CLOCK_MONOTONIC, &ev, &tid) == -1) { perror("timer_create"); return 1; }
    struct itimerspec its = { { 0, 1000000 }, { 0, 1000000 } };   /* 1 ms */
    if (timer_settime(tid, 0, &its, NULL) == -1) { perror("timer_settime"); return 1; }
    g_last_tick = mono_now();

    log_msg(LOG_LVL_INFO, "plantd up: %s, prio %d, physics 1 kHz", PLANT_DEV_PATH, prio);

    /* 5. Forever: block for the next message or pulse, then handle it. */
    dispatch_context_t *ctp = dispatch_context_alloc(dpp);
    for (;;) {
        ctp = dispatch_block(ctp);
        if (!ctp) { perror("dispatch_block"); return 1; }
        dispatch_handler(ctp);
    }
}
#endif /* __QNX__ */
