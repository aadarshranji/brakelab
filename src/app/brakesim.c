/* brakesim.c - offline comparison: ABS on vs off on dry, wet and ice.
 * Runs entirely in one process (no IPC), so it gives the same numbers on
 * Linux and QNX. Writes a CSV trace per run into the output folder.
 * Usage: brakesim [speed_kmh] [out_dir]
 */
#include <stdio.h>
#include <stdlib.h>
#include "../core/sim.h"

int main(int argc, char **argv)
{
    double kmh = argc > 1 ? atof(argv[1]) : 100.0;
    const char *dir = argc > 2 ? argv[2] : ".";
    printf("BrakeLab offline comparison, panic stop from %.0f km/h\n\n", kmh);
    printf("%-6s | %-22s | %-22s | %s\n", "road", "no ABS (wheel locks)", "with ABS", "ABS saves");
    printf("-------+------------------------+------------------------+----------\n");
    for (int s = 0; s < SURF_COUNT; s++) {
        sim_result_t r[2];
        for (int a = 0; a < 2; a++) {
            char path[512];
            snprintf(path, sizeof path, "%s/run_%s_%s.csv", dir,
                     surface_name((surface_t)s), a ? "abs" : "noabs");
            FILE *f = fopen(path, "w");
            r[a] = sim_run((surface_t)s, kmh / 3.6, a, f);
            if (f) fclose(f);
        }
        printf("%-6s | %7.1f m in %5.2f s   | %7.1f m in %5.2f s   | %5.1f m (%.0f%%)\n",
               surface_name((surface_t)s), r[0].stop_distance, r[0].stop_time,
               r[1].stop_distance, r[1].stop_time,
               r[0].stop_distance - r[1].stop_distance,
               100.0 * (r[0].stop_distance - r[1].stop_distance) / r[0].stop_distance);
    }
    printf("\nCSV traces written to %s/run_*.csv (plot with host/plot_run.py)\n", dir);
    return 0;
}
