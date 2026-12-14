/* absd.c - the 200 Hz ABS controller process.
 *
 * Every 5 ms (one timer tick):
 *   1. ask the plant for its state       (QNX: devctl -> MsgSend to plantd)
 *   2. compute a brake torque            (src/core/abs_ctrl.c)
 *   3. send it back to the plant         (doubles as a heartbeat to plantd)
 * Every 100 ms it also pulses the supervisor so it knows absd is alive.
 * It measures its own loop period and counts deadline misses: this is what
 * goes red when a higher-priority CPU hog steals the processor.
 *
 * Usage: absd [-p priority] [-r period_us]
 * Without -p the priority is inherited, so on QNX `on -p 58 ./absd` works.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../core/abs_ctrl.h"
#include "../core/metrics.h"
#include "../platform/device.h"
#include "../platform/ipc.h"
#include "../platform/log.h"
#include "../platform/rtprio.h"
#include "../platform/timer.h"

int main(int argc, char **argv)
{
    int prio = 0;                  /* 0 = keep the priority we were started with */
    long period_us = 5000;
    for (int i = 1; i < argc - 1; i++) {
        if (!strcmp(argv[i], "-p")) prio = atoi(argv[i + 1]);
        if (!strcmp(argv[i], "-r")) period_us = atol(argv[i + 1]);
    }
    log_open("absd");
    /* Without -p we keep the inherited priority, so `on -p 58 ./absd` works.
     * The supervisor always passes -p 50. */
    if (prio > 0 && set_my_priority(prio) != 0) log_msg(LOG_LVL_WARN, "could not set priority %d", prio);
    if (prio <= 0) prio = get_my_priority();
    int plant = -1;
    for (int tries = 0; plant < 0 && tries < 50; tries++) {   /* wait for plantd */
        plant = plant_open();
        if (plant < 0) usleep(100000);
    }
    if (plant < 0) { log_msg(LOG_LVL_ERR, "plant not found"); return 1; }
    int hb = hb_client_open(HB_NAME);            /* optional: supervisor may not run */

    ticker_t *tick = ticker_start(period_us, prio);
    if (!tick) { log_msg(LOG_LVL_ERR, "timer setup failed"); return 1; }

    abs_ctrl_t ctrl;
    abs_init(&ctrl);
    loop_metrics_t m;
    metrics_init(&m, period_us * 1e-6);
    log_msg(LOG_LVL_INFO, "absd up: prio %d, period %ld us, pid %d", prio, period_us, getpid());

    double dt = period_us * 1e-6;
    for (long n = 1;; n++) {
        if (ticker_wait(tick) < 0) break;
        metrics_tick(&m, mono_now());

        plant_state_t st;
        if (plant_cmd(plant, PCMD_GET_STATE, 0, &st) != 0) {
            log_msg(LOG_LVL_ERR, "lost plant"); return 2;
        }
        double torque = abs_step(&ctrl, st.pedal_torque, st.slip, st.v, dt);
        plant_cmd(plant, PCMD_SET_BRAKE, torque, NULL);

        if (n % 20 == 0) {   /* every 100 ms: tell plant (for the dashboard) and supervisor */
            plant_cmd(plant, PCMD_SET_CTRL_INFO, (double)m.misses, NULL);
            if (hb < 0) hb = hb_client_open(HB_NAME);
            if (hb >= 0) hb_beat(hb, HB_CODE_ABSD, (int)m.misses);
        }
        if (n % 200 == 0)    /* once a second */
            log_msg(m.misses ? LOG_LVL_WARN : LOG_LVL_INFO,
                    "loop avg %.2f ms max %.2f ms deadline misses %ld",
                    metrics_avg_period(&m) * 1e3, m.max_period * 1e3, m.misses);
    }
    return 0;
}
