/* timer.h - a periodic "tick" for real-time loops.
 * QNX:   kernel timer that delivers a PULSE to a channel; the loop blocks in
 *        MsgReceive() until the pulse arrives. (src/qnx/timer_qnx.c)
 * Linux: timerfd. (src/posix/timer_posix.c) */
#ifndef TIMER_H
#define TIMER_H
typedef struct ticker ticker_t;
/* prio: priority of the tick pulse on QNX (ignored on Linux), <= 0 = inherit */
ticker_t *ticker_start(long period_us, int prio);
/* Block until the next tick. Returns number of ticks missed (0 normally), -1 on error. */
int       ticker_wait(ticker_t *t);
double    mono_now(void);   /* monotonic seconds, for measuring loop periods */
#endif
