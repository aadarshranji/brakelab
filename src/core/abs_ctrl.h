/* abs_ctrl.h - anti-lock brake controller (portable).
 *
 * Bang-bang with a hold band: if the wheel slips too much (about to lock),
 * ramp the brake torque down; if slip is low, ramp it up; in between, hold.
 * The torque never goes above what the driver asks for with the pedal.
 */
#ifndef ABS_CTRL_H
#define ABS_CTRL_H

typedef struct {
    double slip_hi;      /* above this: release */
    double slip_lo;      /* below this: apply   */
    double ramp_up;      /* N m per second while applying  */
    double ramp_down;    /* N m per second while releasing */
    double min_speed;    /* below this speed ABS hands over to the pedal, m/s */
    /* state */
    int    releasing;
    int    first_cycle;  /* 1 until the first slip spike after the pedal goes down */
    double cmd;          /* last torque command */
} abs_ctrl_t;

void   abs_init(abs_ctrl_t *c);
/* One controller step. Returns the brake torque command in N m. */
double abs_step(abs_ctrl_t *c, double pedal_torque, double slip, double v, double dt);

#endif
