/* plantd_posix.c - Linux STAND-IN for the QNX resource manager.
 * Linux has no resource managers, so this listens on a Unix socket and
 * answers request/reply messages. Same single-threaded shape as the QNX
 * version: one loop waits for either a 1 kHz tick (timerfd) or a client.
 * The physics and command handling are the shared core (src/core/plant.c). */
#ifndef __QNX__
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <sys/un.h>
#include "posix_proto.h"
#include "../core/plant.h"
#include "../platform/device.h"
#include "../platform/log.h"
#include "../platform/rtprio.h"
#include "../platform/timer.h"

#define MAX_CLIENTS 16
static volatile sig_atomic_t g_stop;
static void on_sig(int s) { (void)s; g_stop = 1; }

int main(int argc, char **argv)
{
    int prio = 60;
    for (int i = 1; i < argc - 1; i++)
        if (strcmp(argv[i], "-p") == 0) prio = atoi(argv[i + 1]);
    log_open("plantd");
    if (set_my_priority(prio) != 0) log_msg(LOG_LVL_WARN, "priority %d not allowed here (fine on Linux)", prio);
    signal(SIGINT, on_sig); signal(SIGTERM, on_sig); signal(SIGPIPE, SIG_IGN);

    plant_t plant;
    plant_init(&plant);

    int lfd = socket(AF_UNIX, SOCK_STREAM, 0);
    struct sockaddr_un addr = { .sun_family = AF_UNIX };
    snprintf(addr.sun_path, sizeof addr.sun_path, "%s", PLANT_SOCK_PATH);
    unlink(PLANT_SOCK_PATH);
    if (bind(lfd, (struct sockaddr *)&addr, sizeof addr) || listen(lfd, 8)) {
        perror("plantd bind"); return 1;
    }
    int tfd = timerfd_create(CLOCK_MONOTONIC, 0);
    struct itimerspec its = { { 0, 1000000 }, { 0, 1000000 } };
    timerfd_settime(tfd, 0, &its, NULL);
    double last = mono_now();
    log_msg(LOG_LVL_INFO, "plantd up (Linux stand-in): %s, physics 1 kHz", PLANT_SOCK_PATH);

    struct pollfd fds[2 + MAX_CLIENTS];
    int nclients = 0;
    while (!g_stop) {
        fds[0] = (struct pollfd){ .fd = tfd, .events = POLLIN };
        fds[1] = (struct pollfd){ .fd = lfd, .events = POLLIN };
        if (poll(fds, 2 + nclients, 100) < 0) { if (errno == EINTR) continue; break; }

        if (fds[0].revents & POLLIN) {                    /* physics tick */
            uint64_t exp; if (read(tfd, &exp, sizeof exp) < 0) {}
            double now = mono_now();
            plant_advance(&plant, now - last);
            last = now;
        }
        if ((fds[1].revents & POLLIN) && nclients < MAX_CLIENTS) {   /* new client */
            int c = accept(lfd, NULL, NULL);
            if (c >= 0) fds[2 + nclients++] = (struct pollfd){ .fd = c, .events = POLLIN };
        }
        for (int i = 0; i < nclients; i++) {              /* requests */
            struct pollfd *pf = &fds[2 + i];
            if (!(pf->revents & (POLLIN | POLLHUP | POLLERR))) continue;
            px_req_t rq; px_rep_t rp;
            if (read(pf->fd, &rq, sizeof rq) != sizeof rq) {   /* client gone */
                close(pf->fd);
                fds[2 + i] = fds[2 + --nclients];
                i--;
                continue;
            }
            memset(&rp, 0, sizeof rp);
            if (rq.cmd == PX_READ_LINE) {
                plant_get_state(&plant, &rp.st);
                plant_format_line(&rp.st, rp.line, sizeof rp.line);
            } else {
                rp.status = plant_handle_cmd(&plant, rq.cmd, rq.arg, &rp.st) == 0 ? 0 : EINVAL;
            }
            if (write(pf->fd, &rp, sizeof rp) < 0) {}
        }
    }
    unlink(PLANT_SOCK_PATH);
    log_msg(LOG_LVL_INFO, "plantd exit");
    return 0;
}
#endif
