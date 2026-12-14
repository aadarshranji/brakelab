/* device_qnx.c - plant client on QNX: plain open() + devctl().
 * Under the hood every devctl() is a MsgSend() to plantd, and this thread
 * stays SEND/REPLY-blocked until plantd replies (watch it with `pidin`).
 * QNX also lends plantd our priority while it works on our request
 * (priority inheritance), so a high-priority client is served first.
 * Docs (QNX 8.0, lib_ref): d/devctl.html (returns EOK or an errno value),
 * o/open.html, r/read.html, l/lseek.html. lseek() is handled by the
 * default iofunc handler in plantd (iofunc_func_init fills it in). */
#ifdef __QNX__
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <devctl.h>
#include "plant_devctl.h"
#include "../platform/device.h"

int plant_open(void) { return open(PLANT_DEV_PATH, O_RDWR); }

int plant_cmd(int fd, int cmd, double arg, plant_state_t *out)
{
    int dcmd;
    switch (cmd) {
    case PCMD_GET_STATE: {
        plant_state_t st;
        int rc = devctl(fd, DCMD_PLANT_GET_STATE, &st, sizeof st, NULL);
        if (rc == EOK && out) *out = st;
        return rc;                     /* devctl returns EOK or an errno value */
    }
    case PCMD_SET_BRAKE:   dcmd = DCMD_PLANT_SET_BRAKE;   break;
    case PCMD_SET_PEDAL:   dcmd = DCMD_PLANT_SET_PEDAL;   break;
    case PCMD_SET_SURFACE: dcmd = DCMD_PLANT_SET_SURFACE; break;
    case PCMD_RESET:       dcmd = DCMD_PLANT_RESET;       break;
    case PCMD_SET_CTRL_INFO: dcmd = DCMD_PLANT_SET_CTRL_INFO; break;
    default: return EINVAL;
    }
    int rc = devctl(fd, dcmd, &arg, sizeof arg, NULL);
    if (rc == EOK && out) return plant_cmd(fd, PCMD_GET_STATE, 0, out);
    return rc;
}

int plant_read_line(int fd, char *buf, size_t n)
{
    lseek(fd, 0, SEEK_SET);            /* rewind so plantd sends a fresh line */
    ssize_t r = read(fd, buf, n - 1);
    if (r < 0) return -1;
    buf[r] = 0;
    return (int)r;
}

void plant_close(int fd) { close(fd); }
#endif
