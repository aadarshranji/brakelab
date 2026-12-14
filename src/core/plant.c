/* plant.c - plant service logic shared by the QNX resource manager and the
 * Linux stand-in. No OS calls in here. */
#include "plant.h"
#include <stdio.h>
#include <string.h>

#define ACTUATOR_TAU 0.010   /* brake hydraulics lag, s (first order) */

void plant_init(plant_t *p)
{
    memset(p, 0, sizeof *p);
    vehicle_init(&p->veh, 0.0, SURF_DRY);
    p->brake_start_x = -1;
    p->stop_distance = -1;
    p->last_ctrl_t = -1e9;
}

static int controller_alive(const plant_t *p)
{
    return (p->t - p->last_ctrl_t) <= PLANT_HEARTBEAT_S;
}

void plant_tick(plant_t *p, double dt)
{
    double pedal_torque = p->pedal * PEDAL_MAX_TORQUE;
    double target = controller_alive(p) ? p->ctrl_torque : pedal_torque;
    if (target > pedal_torque) target = pedal_torque;   /* controller may only reduce */

    /* hydraulic lag: applied torque moves toward target */
    p->veh.brake_torque += (target - p->veh.brake_torque) * (dt / ACTUATOR_TAU);

    vehicle_step(&p->veh, dt);
    p->t += dt;

    if (p->pedal > 0 && p->brake_start_x < 0) p->brake_start_x = p->veh.x;
    if (p->veh.v <= 0 && p->brake_start_x >= 0 && p->stop_distance < 0)
        p->stop_distance = p->veh.x - p->brake_start_x;
}

int plant_advance(plant_t *p, double elapsed)
{
    int n = 0;
    if (elapsed > 0.1) elapsed = 0.1;        /* cap catch-up after a long stall */
    p->accum += elapsed;
    while (p->accum >= PLANT_TICK_S) {
        plant_tick(p, PLANT_TICK_S);
        p->accum -= PLANT_TICK_S;
        n++;
    }
    return n;
}

void plant_get_state(const plant_t *p, plant_state_t *s)
{
    memset(s, 0, sizeof *s);
    s->t = p->t;
    s->v = p->veh.v;
    s->wheel_v = p->veh.omega * p->veh.radius;
    s->slip = vehicle_slip(&p->veh);
    s->x = p->veh.x;
    s->pedal_torque = p->pedal * PEDAL_MAX_TORQUE;
    s->brake_torque = p->veh.brake_torque;
    s->stop_distance = p->stop_distance;
    s->surface = p->veh.surface;
    s->failsafe = (p->pedal > 0) && !controller_alive(p);
    s->braking = p->pedal > 0;
    s->stopped = p->veh.v <= 0;
    s->ctrl_misses = p->ctrl_misses;
}

int plant_handle_cmd(plant_t *p, int cmd, double arg, plant_state_t *out)
{
    switch (cmd) {
    case PCMD_GET_STATE:
        break;
    case PCMD_SET_BRAKE:
        if (arg < 0) return -1;
        p->ctrl_torque = arg;
        p->last_ctrl_t = p->t;           /* every command doubles as a heartbeat */
        break;
    case PCMD_SET_PEDAL:
        if (arg < 0 || arg > 1) return -1;
        p->pedal = arg;
        break;
    case PCMD_SET_SURFACE:
        if (arg < 0 || arg >= SURF_COUNT) return -1;
        p->veh.surface = (surface_t)(int)arg;
        break;
    case PCMD_SET_CTRL_INFO:
        if (arg < 0) return -1;
        p->ctrl_misses = (int)arg;
        break;
    case PCMD_RESET: {
        if (arg < 0 || arg > 80) return -1;
        surface_t s = p->veh.surface;
        double last = p->last_ctrl_t - p->t;     /* keep controller liveness */
        int misses = p->ctrl_misses;
        plant_init(p);
        p->ctrl_misses = misses;
        vehicle_init(&p->veh, arg, s);
        p->last_ctrl_t = last;
        break;
    }
    default:
        return -1;
    }
    if (out) plant_get_state(p, out);
    return 0;
}

int plant_format_line(const plant_state_t *s, char *buf, int n)
{
    return snprintf(buf, n,
        "t=%.3f v=%.2f wheel_v=%.2f slip=%.3f x=%.2f pedal=%.0f brake=%.0f "
        "surface=%s failsafe=%d stopped=%d stop_dist=%.2f\n",
        s->t, s->v, s->wheel_v, s->slip, s->x, s->pedal_torque, s->brake_torque,
        surface_name((surface_t)s->surface), s->failsafe, s->stopped, s->stop_distance);
}
