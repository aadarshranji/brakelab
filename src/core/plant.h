/* plant.h - the "vehicle plant" service logic (portable).
 *
 * The plant process owns the physics. Other processes talk to it with
 * small commands (set brake, get state, ...). On QNX the commands arrive as
 * devctl() calls on /dev/brakelab/plant; on Linux over a Unix socket.
 * Both front ends call plant_handle_cmd(), so the behaviour is identical.
 *
 * Fail-safe: if no controller command arrives for 50 ms, the plant assumes
 * the ABS controller is dead and applies the raw pedal torque (wheels lock,
 * longer stop). That is exactly what you see when you kill -9 the controller.
 */
#ifndef PLANT_H
#define PLANT_H

#include "vehicle_model.h"

#define PLANT_TICK_S        0.001   /* physics runs at 1 kHz */
#define PLANT_HEARTBEAT_S   0.050   /* controller silence before fail-safe */
#define PEDAL_MAX_TORQUE    3000.0  /* N m at full pedal */

/* Command codes. Same numbers on Linux and QNX. */
enum {
    PCMD_GET_STATE   = 1,   /* no arg, returns plant_state_t */
    PCMD_SET_BRAKE   = 2,   /* arg = controller torque N m (also a heartbeat) */
    PCMD_SET_PEDAL   = 3,   /* arg = pedal 0..1 */
    PCMD_SET_SURFACE = 4,   /* arg = surface_t */
    PCMD_RESET       = 5,   /* arg = start speed m/s, coasting, pedal 0 */
    PCMD_SET_CTRL_INFO = 6, /* arg = controller deadline-miss count (for telemetry) */
};

/* Snapshot sent to clients. Plain struct of doubles/ints: safe to memcpy. */
typedef struct {
    double t;              /* sim time since reset, s */
    double v;              /* vehicle speed m/s */
    double wheel_v;        /* wheel surface speed m/s */
    double slip;
    double x;              /* distance since reset m */
    double pedal_torque;   /* what the driver asks for, N m */
    double brake_torque;   /* what is applied, N m */
    double stop_distance;  /* distance from first pedal press to stop, -1 if not stopped */
    int    surface;
    int    failsafe;       /* 1 = controller silent, raw pedal applied */
    int    braking;        /* pedal > 0 */
    int    stopped;
    int    ctrl_misses;    /* deadline misses reported by the ABS controller */
} plant_state_t;

typedef struct {
    vehicle_t veh;
    double t;
    double pedal;          /* 0..1 */
    double ctrl_torque;    /* last controller command */
    double last_ctrl_t;    /* sim time of last controller command */
    double brake_start_x;  /* x when the pedal went down, -1 if not yet */
    double stop_distance;
    double accum;          /* real time not yet simulated (see plant_advance) */
    int    ctrl_misses;    /* last value reported with PCMD_SET_CTRL_INFO */
} plant_t;

void plant_init(plant_t *p);
void plant_tick(plant_t *p, double dt);
/* Advance by real elapsed seconds in fixed 1 ms sub-steps. Lets the physics
 * stay correct even if a timer tick arrives late (jitter). Returns steps run. */
int  plant_advance(plant_t *p, double elapsed_s);
void plant_get_state(const plant_t *p, plant_state_t *out);
/* Apply one command. Returns 0 on success, -1 on bad command/arg. */
int  plant_handle_cmd(plant_t *p, int cmd, double arg, plant_state_t *out);
/* Text line, same as `cat /dev/brakelab/plant` prints. Returns length. */
int  plant_format_line(const plant_state_t *s, char *buf, int n);

#endif
