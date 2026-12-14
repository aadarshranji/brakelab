/* test_abs.c - ABS must beat a locked wheel and keep the wheel turning. */
#include "minitest.h"
#include "../src/core/sim.h"
#include "../src/core/abs_ctrl.h"

int main(void)
{
    puts("test_abs");
    for (int s = 0; s < SURF_COUNT; s++) {
        sim_result_t off = sim_run((surface_t)s, 100 / 3.6, 0, NULL);
        sim_result_t on  = sim_run((surface_t)s, 100 / 3.6, 1, NULL);
        char m[128];
        snprintf(m, sizeof m, "%s: ABS %.1f m < no-ABS %.1f m", surface_name((surface_t)s),
                 on.stop_distance, off.stop_distance);
        CHECK(on.stop_distance > 0 && on.stop_distance < off.stop_distance, m);
        snprintf(m, sizeof m, "%s: with ABS wheel locked only %.1f%% of the time", surface_name((surface_t)s),
                 100 * on.locked_fraction);
        CHECK(on.locked_fraction < 0.10, m);
        snprintf(m, sizeof m, "%s: without ABS wheel locked %.0f%% of the time", surface_name((surface_t)s),
                 100 * off.locked_fraction);
        CHECK(off.locked_fraction > 0.8, m);
    }
    sim_result_t a = sim_run(SURF_WET, 27.0, 1, NULL), b = sim_run(SURF_WET, 27.0, 1, NULL);
    CHECK(a.stop_distance == b.stop_distance, "simulation is deterministic");

    abs_ctrl_t c; abs_init(&c);
    CHECK(abs_step(&c, 2000, 0.05, 20, 0.005) == 2000, "first press: full pedal passes through");
    abs_step(&c, 2000, 0.5, 20, 0.005);
    CHECK(c.releasing == 1, "high slip -> release");
    CHECK(abs_step(&c, 0, 0.0, 20, 0.005) == 0, "pedal off -> zero torque");
    return DONE();
}
