/* device_posix.c - Linux stand-in client: blocking request/reply over a Unix
 * socket, which behaves like QNX MsgSend() (caller waits for the reply). */
#ifndef __QNX__
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include "posix_proto.h"
#include "../platform/device.h"

int plant_open(void)
{
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    struct sockaddr_un a = { .sun_family = AF_UNIX };
    snprintf(a.sun_path, sizeof a.sun_path, "%s", PLANT_SOCK_PATH);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0) { close(fd); return -1; }
    return fd;
}

static int xfer(int fd, int cmd, double arg, px_rep_t *rp)
{
    px_req_t rq = { cmd, arg };
    if (write(fd, &rq, sizeof rq) != sizeof rq) return EIO;
    size_t got = 0;
    while (got < sizeof *rp) {
        ssize_t r = read(fd, (char *)rp + got, sizeof *rp - got);
        if (r <= 0) return EIO;
        got += r;
    }
    return rp->status;
}

int plant_cmd(int fd, int cmd, double arg, plant_state_t *out)
{
    px_rep_t rp;
    int rc = xfer(fd, cmd, arg, &rp);
    if (rc == 0 && out) *out = rp.st;
    return rc;
}

int plant_read_line(int fd, char *buf, size_t n)
{
    px_rep_t rp;
    if (xfer(fd, PX_READ_LINE, 0, &rp) != 0) return -1;
    snprintf(buf, n, "%s", rp.line);
    return (int)strlen(buf);
}

void plant_close(int fd) { close(fd); }
#endif
