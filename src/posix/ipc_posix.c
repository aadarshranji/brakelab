/* ipc_posix.c - Linux stand-in for QNX name_attach + pulses:
 * a Unix DATAGRAM socket. Sends never block (MSG_DONTWAIT), like pulses. */
#ifndef __QNX__
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include "../platform/ipc.h"

struct hb_server { int fd; };
typedef struct { int code, value; } hb_msg_t;

static void name_to_path(const char *name, struct sockaddr_un *a)
{
    memset(a, 0, sizeof *a);
    a->sun_family = AF_UNIX;
    snprintf(a->sun_path, sizeof a->sun_path, "/tmp/%s.sock", name);
    for (char *p = a->sun_path + 5; *p; p++) if (*p == '/') *p = '_';
}

int hb_client_open(const char *name)
{
    struct sockaddr_un a;
    name_to_path(name, &a);
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0) { close(fd); return -1; }
    return fd;
}

int hb_beat(int fd, int code, int value)
{
    hb_msg_t m = { code, value };
    return send(fd, &m, sizeof m, MSG_DONTWAIT) == sizeof m ? 0 : -1;
}

hb_server_t *hb_server_open(const char *name)
{
    struct sockaddr_un a;
    name_to_path(name, &a);
    unlink(a.sun_path);
    hb_server_t *s = calloc(1, sizeof *s);
    s->fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (bind(s->fd, (struct sockaddr *)&a, sizeof a) != 0) { close(s->fd); free(s); return NULL; }
    return s;
}

int hb_server_wait(hb_server_t *s, int timeout_ms, int *code, int *value)
{
    struct pollfd p = { .fd = s->fd, .events = POLLIN };
    int r = poll(&p, 1, timeout_ms);
    if (r < 0) return errno == EINTR ? 0 : -1;
    if (r == 0) return 0;
    hb_msg_t m;
    if (recv(s->fd, &m, sizeof m, 0) != sizeof m) return 0;
    *code = m.code; *value = m.value;
    return 1;
}
#endif
