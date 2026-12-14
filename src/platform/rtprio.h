/* rtprio.h - give the calling thread a real-time priority.
 * Uses POSIX pthread_setschedparam(SCHED_FIFO), which QNX implements natively
 * (priorities 1..255, higher wins, always preempts lower). On Linux it needs
 * root or CAP_SYS_NICE; failure is reported but not fatal. */
#ifndef RTPRIO_H
#define RTPRIO_H
int set_my_priority(int prio);   /* 0 ok, else errno */
int get_my_priority(void);       /* current priority of the calling thread */
#endif
