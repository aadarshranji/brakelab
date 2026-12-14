/* sim.h - offline, single-process braking run (portable).
 * Runs plant + ABS in one loop with no IPC, as fast as the CPU allows.
 * Used by unit tests and by the `brakesim` comparison tool. */
#ifndef SIM_H
#define SIM_H
#include <stdio.h>
#include "vehicle_model.h"

typedef struct {
    double stop_distance;   /* m */
    double stop_time;       /* s */
    double max_slip_after_first_100ms;
    double locked_fraction; /* share of braking time with slip > 0.9 */
} sim_result_t;

/* use_abs = 0 means no controller: the plant falls back to raw pedal.
 * csv may be NULL; otherwise a trace row is written every 5 ms. */
sim_result_t sim_run(surface_t s, double speed_mps, int use_abs, FILE *csv);

#endif
