/* device.h - how a client talks to the plant process.
 * QNX:   open("/dev/brakelab/plant") + devctl()   (src/qnx/device_qnx.c)
 * Linux: Unix socket request/reply stand-in       (src/posix/device_posix.c)
 * Callers do not care which one they get. */
#ifndef DEVICE_H
#define DEVICE_H
#include <stddef.h>
#include "../core/plant.h"

#define PLANT_DEV_PATH "/dev/brakelab/plant"          /* QNX path */
#define PLANT_SOCK_PATH "/tmp/brakelab_plant.sock"    /* Linux stand-in */

int  plant_open(void);                                 /* handle >= 0, or -1 */
/* Send one PCMD_* command. out may be NULL. Returns 0 or an errno value. */
int  plant_cmd(int h, int cmd, double arg, plant_state_t *out);
/* Get the same text line `cat /dev/brakelab/plant` prints. */
int  plant_read_line(int h, char *buf, size_t n);
void plant_close(int h);
#endif
