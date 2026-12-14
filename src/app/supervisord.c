/* supervisord.c - starts the BrakeLab processes and restarts any that die.
 *
 * QNX's microkernel runs drivers and services as ordinary processes, so a
 * crash is contained: here, if absd is killed (kill -9) the plant keeps
 * running in fail-safe mode and this supervisor brings absd back.
 * Two ways to notice a problem:
 *   - the child exits             (waitpid)
 *   - the child stops pulsing     (no heartbeat for 500 ms: hung, so kill + restart)
 * Heartbeats arrive as pulses on the name "brakelab/supervisor" (QNX) or a
 * datagram socket (Linux), see src/platform/ipc.h.
 *
 * Usage: supervisord [bin_dir]     (default: directory of this program)
 */
#include <errno.h>
#include <libgen.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../platform/ipc.h"
#include "../platform/log.h"
#include "../platform/rtprio.h"
#include "../platform/timer.h"

extern char **environ;

typedef struct {
    const char *name;
    const char *prio;
    int hb_code;            /* 0 = no heartbeat expected */
    pid_t pid;
    double last_hb;
    int restarts;
} child_t;

static child_t kids[] = {
    { "plantd", "60", 0,              0, 0, 0 },
    { "absd",   "50", HB_CODE_ABSD,   0, 0, 0 },
    { "telemd", "20", HB_CODE_TELEMD, 0, 0, 0 },
};
#define NKIDS (int)(sizeof kids / sizeof kids[0])
static char g_dir[512];
static volatile sig_atomic_t g_stop;
static void on_sig(int s) { (void)s; g_stop = 1; }

static void start(child_t *k)
{
    char path[600];
    snprintf(path, sizeof path, "%s/%s", g_dir, k->name);
    char *argv[] = { (char *)k->name, "-p", (char *)k->prio,
                     !strcmp(k->name, "telemd") ? "-q" : NULL, NULL };
    if (posix_spawn(&k->pid, path, NULL, NULL, argv, environ) != 0) {
        log_msg(LOG_LVL_ERR, "spawn %s failed", path);
        k->pid = 0;
        return;
    }
    k->last_hb = mono_now() + 1.0;   /* 1 s grace period to start up */
    log_msg(LOG_LVL_INFO, "started %s (pid %d)", k->name, k->pid);
}

int main(int argc, char **argv)
{
    char self[512];
    snprintf(self, sizeof self, "%s", argv[0]);
    snprintf(g_dir, sizeof g_dir, "%s", argc > 1 ? argv[1] : dirname(self));
    log_open("supervisord");
    set_my_priority(70);
    signal(SIGINT, on_sig);
    signal(SIGTERM, on_sig);

    hb_server_t *hb = hb_server_open(HB_NAME);
    if (!hb) { log_msg(LOG_LVL_ERR, "cannot open heartbeat channel"); return 1; }

    for (int i = 0; i < NKIDS; i++) {
        start(&kids[i]);
        if (i == 0) usleep(300000);   /* let plantd create its device first */
    }

    while (!g_stop) {
        int code, value;
        int got = hb_server_wait(hb, 100, &code, &value);
        double now = mono_now();
        if (got == 1)
            for (int i = 0; i < NKIDS; i++)
                if (kids[i].hb_code == code) kids[i].last_hb = now;

        for (int i = 0; i < NKIDS; i++) {
            child_t *k = &kids[i];
            int st;
            if (k->pid > 0 && waitpid(k->pid, &st, WNOHANG) == k->pid) {
                log_msg(LOG_LVL_WARN, "%s (pid %d) died (%s %d), restarting", k->name, k->pid,
                        WIFSIGNALED(st) ? "signal" : "exit",
                        WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st));
                k->restarts++;
                start(k);
            } else if (k->pid > 0 && k->hb_code && now - k->last_hb > 0.5) {
                log_msg(LOG_LVL_WARN, "%s (pid %d) missed heartbeats, killing and restarting",
                        k->name, k->pid);
                kill(k->pid, SIGKILL);
                waitpid(k->pid, &st, 0);
                k->restarts++;
                start(k);
            }
        }
    }
    for (int i = NKIDS - 1; i >= 0; i--)
        if (kids[i].pid > 0) { kill(kids[i].pid, SIGTERM); waitpid(kids[i].pid, NULL, 0); }
    log_msg(LOG_LVL_INFO, "supervisord exit (restarts: absd %d)", kids[1].restarts);
    return 0;
}
