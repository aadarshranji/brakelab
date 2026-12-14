/* hogd.c - a deliberate CPU hog for the real-time scheduling demo.
 * Runs N busy threads at a chosen priority. On QNX with SCHED_FIFO:
 *   hog priority > absd priority  -> absd starves, deadline misses climb
 *   hog priority < absd priority  -> absd preempts the hog, no misses
 * Meaningful on QNX (or Linux as root with RT scheduling). On a normal Linux
 * user account the priority call fails and the effect is just "busy CPU".
 * Usage: hogd [-p prio] [-n threads] [-t seconds]
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../platform/log.h"
#include "../platform/rtprio.h"

static int g_prio = 55;
static volatile int g_run = 1;

static void *spin(void *arg)
{
    (void)arg;
    set_my_priority(g_prio);
    volatile unsigned long x = 0;
    while (g_run) x++;          /* never blocks: only preemption can stop it */
    return NULL;
}

int main(int argc, char **argv)
{
    int n = 1, secs = 10;
    for (int i = 1; i < argc - 1; i++) {
        if (!strcmp(argv[i], "-p")) g_prio = atoi(argv[i + 1]);
        if (!strcmp(argv[i], "-n")) n = atoi(argv[i + 1]);
        if (!strcmp(argv[i], "-t")) secs = atoi(argv[i + 1]);
    }
    log_open("hogd");
    log_msg(LOG_LVL_INFO, "hogging %d thread(s) at prio %d for %d s", n, g_prio, secs);
    /* main thread must outrank the hogs, or on one CPU it would never wake
     * up to stop them. It sleeps almost the whole time, so it costs nothing. */
    set_my_priority(g_prio + 1);
    pthread_t th[64];
    if (n > 64) n = 64;
    for (int i = 0; i < n; i++) pthread_create(&th[i], NULL, spin, NULL);
    sleep(secs);       /* main thread sleeps (blocked, uses no CPU) */
    g_run = 0;
    for (int i = 0; i < n; i++) pthread_join(th[i], NULL);
    log_msg(LOG_LVL_INFO, "hog done");
    return 0;
}
