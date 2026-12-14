/* metrics.h - loop timing statistics (portable).
 * A real-time loop has a deadline: here, "the next tick must start within
 * 1.5 x the nominal period". Each late tick is a deadline miss. */
#ifndef METRICS_H
#define METRICS_H

typedef struct {
    double nominal_s;
    double last_t;
    double max_period;
    double sum_period;
    long   samples;
    long   misses;
} loop_metrics_t;

void   metrics_init(loop_metrics_t *m, double nominal_period_s);
/* Call once per loop with the current monotonic time in seconds.
 * Returns 1 if this tick was a deadline miss. */
int    metrics_tick(loop_metrics_t *m, double now_s);
double metrics_avg_period(const loop_metrics_t *m);

#endif
