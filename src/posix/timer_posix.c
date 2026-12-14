/* timer_posix.c - Linux stand-in for QNX timer pulses: a timerfd.
 * read() blocks until the timer expires, a bit like MsgReceive() on a pulse. */
#ifndef __QNX__
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <sys/timerfd.h>
#include "../platform/timer.h"

struct ticker { int fd; };

ticker_t *ticker_start(long period_us, int prio)
{
    (void)prio;
    ticker_t *t = calloc(1, sizeof *t);
    t->fd = timerfd_create(CLOCK_MONOTONIC, 0);
    if (t->fd < 0) { free(t); return NULL; }
    struct itimerspec its;
    its.it_value.tv_sec = period_us / 1000000;
    its.it_value.tv_nsec = (period_us % 1000000) * 1000;
    its.it_interval = its.it_value;
    timerfd_settime(t->fd, 0, &its, NULL);
    return t;
}

int ticker_wait(ticker_t *t)
{
    uint64_t expirations;
    if (read(t->fd, &expirations, sizeof expirations) != sizeof expirations) return -1;
    return (int)(expirations - 1);
}

double mono_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}
#endif
