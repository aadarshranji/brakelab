#include "metrics.h"

void metrics_init(loop_metrics_t *m, double nominal)
{
    m->nominal_s = nominal; m->last_t = -1; m->max_period = 0;
    m->sum_period = 0; m->samples = 0; m->misses = 0;
}

int metrics_tick(loop_metrics_t *m, double now)
{
    int miss = 0;
    if (m->last_t >= 0) {
        double p = now - m->last_t;
        if (p > m->max_period) m->max_period = p;
        m->sum_period += p;
        m->samples++;
        if (p > 1.5 * m->nominal_s) { m->misses++; miss = 1; }
    }
    m->last_t = now;
    return miss;
}

double metrics_avg_period(const loop_metrics_t *m)
{
    return m->samples ? m->sum_period / m->samples : 0.0;
}
