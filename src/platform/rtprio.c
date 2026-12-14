/* rtprio.c - same code on QNX and Linux (both are POSIX).
 * QNX 8.0 docs: lib_ref p/pthread_setschedparam.html,
 * p/pthread_getschedparam.html; priorities 1..255 for SCHED_FIFO, higher
 * values beyond the unprivileged range need root (run the demo as root). */
#include "rtprio.h"
#include <pthread.h>
#include <sched.h>
#include <string.h>

int set_my_priority(int prio)
{
    struct sched_param sp;
    memset(&sp, 0, sizeof sp);
    sp.sched_priority = prio;
    /* SCHED_FIFO: run until we block or something of higher priority is ready.
     * On QNX this is what makes the ABS loop beat a lower-priority CPU hog. */
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
}

int get_my_priority(void)
{
    struct sched_param sp;
    int policy;
    if (pthread_getschedparam(pthread_self(), &policy, &sp) != 0) return -1;
    return sp.sched_priority;
}
