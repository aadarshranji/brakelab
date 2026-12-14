/* vehicle_model.c - quarter-car physics. Pure C, unit tested on Linux. */
#include "vehicle_model.h"
#include <math.h>
#include <string.h>

#define G 9.81

/* Tyre curves. Plausible textbook-style numbers, tuned so the
 * "locked wheel" grip is clearly lower than the peak grip. Not measured data. */
static const tyre_params_t TYRES[SURF_COUNT] = {
    [SURF_DRY] = { 10.0, 1.60, 1.00 },   /* peak ~1.0, locked ~0.71 */
    [SURF_WET] = { 12.0, 1.70, 0.70 },   /* peak ~0.7, locked ~0.40 */
    [SURF_ICE] = {  5.0, 1.80, 0.20 },   /* peak ~0.2, locked ~0.12 */
};

void vehicle_init(vehicle_t *veh, double speed_mps, surface_t s)
{
    memset(veh, 0, sizeof *veh);
    veh->mass = 350.0;            /* 1400 kg car / 4 */
    veh->wheel_inertia = 1.2;
    veh->radius = 0.30;
    veh->surface = s;
    veh->v = speed_mps;
    veh->omega = speed_mps / veh->radius;   /* start rolling, zero slip */
}

double tyre_mu(surface_t s, double slip)
{
    const tyre_params_t *t = &TYRES[s];
    return t->D * sin(t->C * atan(t->B * slip));
}

double vehicle_slip(const vehicle_t *veh)
{
    if (veh->v < 0.5) return 0.0;              /* slip undefined near standstill */
    double s = (veh->v - veh->omega * veh->radius) / veh->v;
    if (s < 0) s = 0;
    if (s > 1) s = 1;
    return s;
}

void vehicle_step(vehicle_t *veh, double dt)
{
    if (veh->v <= 0.0) { veh->v = 0; veh->omega = 0; return; }

    double fz = veh->mass * G;                      /* normal load */
    double slip = (veh->v - veh->omega * veh->radius) / veh->v;
    if (slip < 0) slip = 0;
    if (slip > 1) slip = 1;
    double fx = tyre_mu(veh->surface, slip) * fz;   /* braking force from road */

    /* body slows down because the road pushes back on the tyre */
    veh->v -= (fx / veh->mass) * dt;
    /* wheel: road force spins it up, brake torque slows it down */
    veh->omega += ((fx * veh->radius - veh->brake_torque) / veh->wheel_inertia) * dt;

    if (veh->omega < 0) veh->omega = 0;             /* brakes cannot spin it backwards */
    if (veh->v < 0.05) { veh->v = 0; veh->omega = 0; }
    if (veh->omega * veh->radius > veh->v) veh->omega = veh->v / veh->radius;
    veh->x += veh->v * dt;
}

const char *surface_name(surface_t s)
{
    static const char *n[] = { "dry", "wet", "ice" };
    return (s >= 0 && s < SURF_COUNT) ? n[s] : "?";
}

int surface_from_name(const char *name)
{
    for (int i = 0; i < SURF_COUNT; i++)
        if (strcmp(name, surface_name((surface_t)i)) == 0) return i;
    return -1;
}
