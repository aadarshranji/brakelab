/* ctl.c - command-line remote control for the plant. Drives demos.
 *   ctl read                    one state line (on QNX, same as cat /dev/brakelab/plant)
 *   ctl surface dry|wet|ice
 *   ctl pedal 0..1
 *   ctl reset <km/h>            set speed, pedal off
 *   ctl run <surface> [km/h]    full panic stop, prints stopping distance
 *   ctl watch                   live text dashboard (Ctrl+C to quit)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../core/vehicle_model.h"
#include "../platform/device.h"

static int usage(void)
{
    fprintf(stderr, "usage: ctl read | surface dry|wet|ice | pedal X | reset KMH | run SURFACE [KMH] | watch\n");
    return 2;
}

static void bar(double frac, int width)
{
    int n = (int)(frac * width + 0.5);
    for (int i = 0; i < width; i++) putchar(i < n ? '#' : '.');
}

int main(int argc, char **argv)
{
    if (argc < 2) return usage();
    int h = plant_open();
    if (h < 0) { fprintf(stderr, "ctl: plant not running (start plantd first)\n"); return 1; }
    plant_state_t s;
    const char *c = argv[1];

    if (!strcmp(c, "read")) {
        char line[256];
        if (plant_read_line(h, line, sizeof line) < 0) return 1;
        fputs(line, stdout);
    } else if (!strcmp(c, "surface") && argc > 2) {
        int sf = surface_from_name(argv[2]);
        if (sf < 0) return usage();
        return plant_cmd(h, PCMD_SET_SURFACE, sf, NULL) ? 1 : 0;
    } else if (!strcmp(c, "pedal") && argc > 2) {
        return plant_cmd(h, PCMD_SET_PEDAL, atof(argv[2]), NULL) ? 1 : 0;
    } else if (!strcmp(c, "reset") && argc > 2) {
        return plant_cmd(h, PCMD_RESET, atof(argv[2]) / 3.6, NULL) ? 1 : 0;
    } else if (!strcmp(c, "run") && argc > 2) {
        int sf = surface_from_name(argv[2]);
        double kmh = argc > 3 ? atof(argv[3]) : 100;
        if (sf < 0) return usage();
        plant_cmd(h, PCMD_SET_PEDAL, 0, NULL);
        plant_cmd(h, PCMD_SET_SURFACE, sf, NULL);
        plant_cmd(h, PCMD_RESET, kmh / 3.6, NULL);
        usleep(200000);
        plant_cmd(h, PCMD_SET_PEDAL, 1.0, NULL);         /* panic stop */
        int failsafe_n = 0, samples = 0;
        double t0 = 0;
        for (int i = 0; i < 6000; i++) {                 /* up to 60 s */
            usleep(10000);
            if (plant_cmd(h, PCMD_GET_STATE, 0, &s)) return 1;
            if (i == 0) t0 = s.t;
            failsafe_n += s.failsafe; samples++;
            if (s.stopped) break;
        }
        plant_cmd(h, PCMD_SET_PEDAL, 0, NULL);
        /* A short scheduling hiccup can trip the 50 ms fail-safe for one or two
         * samples; only call ABS "lost" if it was missing for >10% of the stop. */
        double lost = samples ? (double)failsafe_n / samples : 0;
        printf("RESULT surface=%s speed=%.0f stop_distance=%.1f m time=%.2f s abs=%s"
               " failsafe_samples=%d/%d ctrl_misses=%d\n",
               argv[2], kmh, s.stop_distance, s.t - t0,
               lost > 0.10 ? "OFF/LOST (fail-safe raw pedal)" :
               failsafe_n ? "ON (brief fail-safe blips)" : "ON",
               failsafe_n, samples, s.ctrl_misses);
    } else if (!strcmp(c, "watch")) {
        for (;;) {
            if (plant_cmd(h, PCMD_GET_STATE, 0, &s)) return 1;
            printf("\033[H\033[2J BrakeLab live  (surface: %s)\n\n", surface_name((surface_t)s.surface));
            printf(" vehicle  %6.1f km/h  ", s.v * 3.6); bar(s.v / 30.0, 40); puts("");
            printf(" wheel    %6.1f km/h  ", s.wheel_v * 3.6); bar(s.wheel_v / 30.0, 40); puts("");
            printf(" slip     %6.2f       ", s.slip); bar(s.slip, 40); puts("");
            printf(" brake    %6.0f Nm    ", s.brake_torque); bar(s.brake_torque / PEDAL_MAX_TORQUE, 40); puts("");
            printf(" ABS deadline misses %d\n", s.ctrl_misses);
            printf("\n distance %.1f m   %s\n", s.x,
                   s.failsafe ? "!! ABS CONTROLLER SILENT: FAIL-SAFE RAW PEDAL !!" : "ABS controller alive");
            if (s.stop_distance >= 0) printf(" STOPPED in %.1f m\n", s.stop_distance);
            fflush(stdout);
            usleep(100000);
        }
    } else {
        return usage();
    }
    plant_close(h);
    return 0;
}
