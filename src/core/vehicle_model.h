/* vehicle_model.h - quarter-car braking physics (portable, no QNX headers).
 *
 * "Quarter car" = one wheel carrying a quarter of the car's mass.
 * Two speeds matter:
 *   v      vehicle (body) speed, m/s
 *   omega  wheel rotation speed, rad/s  (wheel surface speed = omega * R)
 * Slip = (v - omega*R) / v.  0 = rolling freely, 1 = wheel locked (skidding).
 * Tyre grip mu depends on slip (Pacejka "magic formula"): it peaks around
 * slip 0.1-0.2 and drops when the wheel locks. ABS exists to stay near the peak.
 */
#ifndef VEHICLE_MODEL_H
#define VEHICLE_MODEL_H

typedef enum { SURF_DRY = 0, SURF_WET = 1, SURF_ICE = 2, SURF_COUNT } surface_t;

typedef struct {
    double B, C, D;          /* Pacejka stiffness, shape, peak factors */
} tyre_params_t;

typedef struct {
    /* constants */
    double mass;             /* kg, quarter of the car */
    double wheel_inertia;    /* kg m^2 */
    double radius;           /* m */
    surface_t surface;
    /* state */
    double v;                /* vehicle speed m/s */
    double omega;            /* wheel speed rad/s */
    double x;                /* distance travelled m */
    double brake_torque;     /* torque actually applied at the wheel, N m */
} vehicle_t;

void   vehicle_init(vehicle_t *veh, double speed_mps, surface_t s);
double tyre_mu(surface_t s, double slip);
double vehicle_slip(const vehicle_t *veh);
/* Advance physics by dt seconds with brake_torque already set. */
void   vehicle_step(vehicle_t *veh, double dt);
const char *surface_name(surface_t s);
int    surface_from_name(const char *name);   /* -1 if unknown */

#endif
