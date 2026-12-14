/* abs_ctrl.c - slip-targeting ABS. Pure logic, no OS calls. */
#include "abs_ctrl.h"

void abs_init(abs_ctrl_t *c)
{
    c->slip_hi = 0.18;
    c->slip_lo = 0.10;
    c->ramp_up = 6000.0;     /* tuned with an offline sweep */
    c->ramp_down = 20000.0;
    c->min_speed = 1.5;
    c->releasing = 0;
    c->first_cycle = 1;
    c->cmd = 0.0;
}

double abs_step(abs_ctrl_t *c, double pedal, double slip, double v, double dt)
{
    if (pedal <= 0) {                /* driver off the brake: re-arm */
        c->first_cycle = 1;
        c->releasing = 0;
        c->cmd = 0;
        return 0;
    }
    /* First press: let full pedal through until the wheel starts to slip
     * too much. Only then does the ABS cycling begin. */
    if (c->first_cycle) {
        if (slip <= c->slip_hi) { c->cmd = pedal; return c->cmd; }
        c->first_cycle = 0;
    }
    if (v < c->min_speed) {          /* nearly stopped: just pass the pedal through */
        c->releasing = 0;
        c->cmd = pedal;
        return c->cmd;
    }
    /* three zones: too much slip -> release, too little -> apply,
     * in between (near peak grip) -> hold the torque steady */
    if (slip > c->slip_hi) {
        c->releasing = 1;
        c->cmd -= c->ramp_down * dt;
    } else if (slip < c->slip_lo) {
        c->releasing = 0;
        c->cmd += c->ramp_up * dt;
    }

    if (c->cmd < 0) c->cmd = 0;
    if (c->cmd > pedal) c->cmd = pedal;
    return c->cmd;
}
