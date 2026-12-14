/* telemd.c - telemetry: samples the plant at 50 Hz, writes CSV, and can
 * stream newline-delimited JSON over TCP to the host dashboard
 * (host/dash_server.py). Low priority on purpose: nice to have, never
 * allowed to disturb control.
 *
 * Usage: telemd [-p prio] [-o file.csv] [-h host_ip] [-P port] [-q]
 * Or set environment variables (handy because supervisord starts telemd):
 *   BRAKELAB_DASH_HOST=192.168.122.1   dashboard machine IP (QEMU bridge host)
 *   BRAKELAB_DASH_PORT=5555
 * If the dashboard is not up yet, telemd retries every 2 s.
 *
 * Sockets: plain BSD sockets. On QNX 8.0 these come from io-sock and you
 * link with -lsocket (QNX 8.0 docs: qnxsdp.migration topic/migrate_app.html
 * "link against the libsocket.so shared library"; utilities q/qcc.html).
 */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "../platform/device.h"
#include "../platform/ipc.h"
#include "../platform/log.h"
#include "../platform/rtprio.h"
#include "../platform/timer.h"

static int tcp_connect(const char *host, int port)
{
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port) };
    if (inet_pton(AF_INET, host, &a.sin_addr) != 1) return -1;   /* needs a dotted IP */
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    /* Non-blocking connect with a 200 ms limit: a wrong IP must never stall
     * this loop, or the supervisor would see missed heartbeats. */
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0) {
        if (errno != EINPROGRESS) { close(fd); return -1; }
        struct pollfd p = { .fd = fd, .events = POLLOUT };
        int err = 0; socklen_t el = sizeof err;
        if (poll(&p, 1, 200) != 1 || getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &el) != 0 || err) {
            close(fd); return -1;
        }
    }
    return fd;   /* stays non-blocking: a slow dashboard just loses samples */
}

int main(int argc, char **argv)
{
    int prio = 20, port = 5555, quiet = 0;
    const char *csv_path = "/tmp/brakelab.csv", *host = getenv("BRAKELAB_DASH_HOST");
    if (getenv("BRAKELAB_DASH_PORT")) port = atoi(getenv("BRAKELAB_DASH_PORT"));
    if (host && !*host) host = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-q")) quiet = 1;
        else if (i + 1 < argc && !strcmp(argv[i], "-p")) prio = atoi(argv[++i]);
        else if (i + 1 < argc && !strcmp(argv[i], "-o")) csv_path = argv[++i];
        else if (i + 1 < argc && !strcmp(argv[i], "-h")) host = argv[++i];
        else if (i + 1 < argc && !strcmp(argv[i], "-P")) port = atoi(argv[++i]);
    }
    log_open("telemd");
    signal(SIGPIPE, SIG_IGN);           /* dashboard closing must not kill us */
    set_my_priority(prio);
    int plant = -1;
    for (int i = 0; plant < 0 && i < 50; i++) { plant = plant_open(); if (plant < 0) usleep(100000); }
    if (plant < 0) { log_msg(LOG_LVL_ERR, "plant not found"); return 1; }

    FILE *csv = fopen(csv_path, "w");
    if (csv) fprintf(csv, "t,v,wheel_v,slip,brake_torque,pedal_torque,x,failsafe,surface\n");
    int sock = host ? tcp_connect(host, port) : -1;
    if (host && sock < 0) log_msg(LOG_LVL_WARN, "no dashboard at %s:%d yet, will retry every 2 s", host, port);
    if (sock >= 0) log_msg(LOG_LVL_INFO, "streaming JSON to dashboard %s:%d", host, port);
    int hb = hb_client_open(HB_NAME);
    ticker_t *tick = ticker_start(20000, prio);   /* 50 Hz */
    log_msg(LOG_LVL_INFO, "telemd up: csv %s", csv_path);

    for (long n = 1;; n++) {
        if (ticker_wait(tick) < 0) break;
        plant_state_t s;
        if (plant_cmd(plant, PCMD_GET_STATE, 0, &s) != 0) { log_msg(LOG_LVL_ERR, "lost plant"); return 2; }
        if (csv && s.braking) {
            fprintf(csv, "%.3f,%.3f,%.3f,%.4f,%.1f,%.1f,%.3f,%d,%d\n", s.t, s.v, s.wheel_v,
                    s.slip, s.brake_torque, s.pedal_torque, s.x, s.failsafe, s.surface);
            fflush(csv);
        }
        if (host && sock < 0 && n % 100 == 0) {          /* retry every 2 s */
            sock = tcp_connect(host, port);
            if (sock >= 0) log_msg(LOG_LVL_INFO, "dashboard connected %s:%d", host, port);
        }
        if (sock >= 0) {
            char j[400];
            int len = snprintf(j, sizeof j,
                "{\"t\":%.3f,\"v\":%.3f,\"wheel_v\":%.3f,\"slip\":%.4f,\"brake\":%.1f,"
                "\"pedal\":%.1f,\"x\":%.2f,\"braking\":%d,\"failsafe\":%d,\"stopped\":%d,"
                "\"stop_dist\":%.2f,\"surface\":%d,\"misses\":%d}\n",
                s.t, s.v, s.wheel_v, s.slip, s.brake_torque, s.pedal_torque, s.x, s.braking,
                s.failsafe, s.stopped, s.stop_distance, s.surface, s.ctrl_misses);
            ssize_t w = send(sock, j, len, 0);
            if (w < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                /* dashboard busy: drop this sample (partial lines are rare) */
            } else if (w < 0) {
                log_msg(LOG_LVL_WARN, "dashboard connection lost, will retry");
                close(sock); sock = -1;
            }
        }
        if (!quiet && n % 10 == 0) {     /* 5 Hz console line */
            printf("\r v=%6.2f km/h  wheel=%6.2f km/h  slip=%4.2f  brake=%5.0f Nm  %s   ",
                   s.v * 3.6, s.wheel_v * 3.6, s.slip, s.brake_torque,
                   s.failsafe ? "FAILSAFE (no ABS)" : "ok");
            fflush(stdout);
        }
        if (n % 5 == 0) {
            if (hb < 0) hb = hb_client_open(HB_NAME);
            if (hb >= 0) hb_beat(hb, HB_CODE_TELEMD, 0);
        }
    }
    return 0;
}
