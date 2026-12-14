/* test_vehicle.c - physics sanity checks. */
#include <math.h>
#include "minitest.h"
#include "../src/core/vehicle_model.h"
#include "../src/core/plant.h"

int main(void)
{
    puts("test_vehicle");
    CHECK(tyre_mu(SURF_DRY, 0) == 0, "no slip, no grip force");
    CHECK(tyre_mu(SURF_DRY, 0.12) > tyre_mu(SURF_DRY, 1.0), "dry: peak grip beats locked wheel");
    CHECK(tyre_mu(SURF_ICE, 0.12) < tyre_mu(SURF_WET, 0.12) &&
          tyre_mu(SURF_WET, 0.12) < tyre_mu(SURF_DRY, 0.12), "ice < wet < dry");

    vehicle_t v; vehicle_init(&v, 20, SURF_DRY);
    for (int i = 0; i < 1000; i++) vehicle_step(&v, 0.001);
    CHECK(fabs(v.v - 20) < 0.01, "no brake: car keeps rolling");
    CHECK(vehicle_slip(&v) < 0.001, "no brake: zero slip");

    v.brake_torque = 3000;
    for (int i = 0; i < 300; i++) vehicle_step(&v, 0.001);
    CHECK(vehicle_slip(&v) > 0.9, "big torque locks the wheel");

    plant_t p; plant_init(&p);
    plant_handle_cmd(&p, PCMD_RESET, 20, NULL);
    plant_handle_cmd(&p, PCMD_SET_PEDAL, 1, NULL);
    plant_state_t s;
    for (int i = 0; i < 100; i++) plant_tick(&p, 0.001);
    plant_get_state(&p, &s);
    CHECK(s.failsafe == 1, "plant: no controller -> fail-safe flag");
    plant_handle_cmd(&p, PCMD_SET_BRAKE, 500, &s);
    CHECK(s.failsafe == 0, "plant: controller command clears fail-safe");
    CHECK(plant_handle_cmd(&p, PCMD_SET_PEDAL, 2, NULL) == -1, "plant: rejects pedal > 1");
    CHECK(plant_handle_cmd(&p, 99, 0, NULL) == -1, "plant: rejects unknown command");
    CHECK(plant_advance(&p, 0.0105) == 10, "plant_advance: 10.5 ms = 10 steps");
    char line[256];
    CHECK(plant_format_line(&s, line, sizeof line) > 20, "text line for cat");
    return DONE();
}
