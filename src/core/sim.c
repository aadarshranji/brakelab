#include "sim.h"
#include "plant.h"
#include "abs_ctrl.h"

sim_result_t sim_run(surface_t s, double speed, int use_abs, FILE *csv)
{
    plant_t p; abs_ctrl_t c; plant_state_t st;
    sim_result_t r = { -1, -1, 0, 0 };
    long braking_ticks = 0, locked_ticks = 0;

    plant_init(&p);
    abs_init(&c);
    plant_handle_cmd(&p, PCMD_SET_SURFACE, s, NULL);
    plant_handle_cmd(&p, PCMD_RESET, speed, NULL);
    plant_handle_cmd(&p, PCMD_SET_PEDAL, 1.0, NULL);   /* panic stop */

    if (csv) fprintf(csv, "t,v,wheel_v,slip,brake_torque,x,abs\n");
    for (long i = 0; i < 120000; i++) {               /* max 120 s */
        if (use_abs && i % 5 == 0) {                   /* 200 Hz controller */
            plant_get_state(&p, &st);
            double cmd = abs_step(&c, st.pedal_torque, st.slip, st.v, 0.005);
            plant_handle_cmd(&p, PCMD_SET_BRAKE, cmd, NULL);
        }
        plant_tick(&p, PLANT_TICK_S);
        plant_get_state(&p, &st);
        braking_ticks++;
        if (st.slip > 0.9) locked_ticks++;
        if (st.t > 0.1 && st.slip > r.max_slip_after_first_100ms)
            r.max_slip_after_first_100ms = st.slip;
        if (csv && i % 5 == 0)
            fprintf(csv, "%.3f,%.3f,%.3f,%.4f,%.1f,%.3f,%d\n",
                    st.t, st.v, st.wheel_v, st.slip, st.brake_torque, st.x, use_abs);
        if (st.stopped) { r.stop_distance = st.stop_distance; r.stop_time = st.t; break; }
    }
    r.locked_fraction = braking_ticks ? (double)locked_ticks / braking_ticks : 0;
    return r;
}
