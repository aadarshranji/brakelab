/* log_slog2.c - logging with slog2, QNX's system logger.
 * Logs go to a RAM buffer owned by the slogger2 service; read them with
 * `slog2info` (all) or `slog2info -w` (follow live). Link with -lslog2.
 *
 * QNX 8.0 doc pages this file relies on (C Library Reference):
 *   slog2_register()  .../com.qnx.doc.neutrino.lib_ref/topic/s/slog2_register.html
 *     int slog2_register(slog2_buffer_set_config_t *config,
 *                        slog2_buffer_t *handles, uint32_t flags);
 *     returns 0 on success, -1 + errno; fails with ENOENT if slogger2 is not
 *     running. num_pages is in 4 KB pages. Library: -l slog2.
 *   slog2c()          .../com.qnx.doc.neutrino.lib_ref/topic/s/slog2c.html
 *     int slog2c(slog2_buffer_t buffer, uint16_t code, uint8_t severity,
 *                const char *data);   header <sys/slog2.h>
 * (Base URL: https://www.qnx.com/developers/docs/8.0/)
 *
 * If slogger2 is not running we still print to stderr, so nothing is lost.
 */
#ifdef __QNX__
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/slog2.h>
#include "../platform/log.h"

static slog2_buffer_t g_buf;
static int g_ok;
static char g_name[32];

void log_open(const char *name)
{
    slog2_buffer_set_config_t cfg;
    memset(&cfg, 0, sizeof cfg);
    snprintf(g_name, sizeof g_name, "%s", name);
    cfg.buffer_set_name = g_name;          /* docs: use the process name */
    cfg.num_buffers = 1;
    cfg.verbosity_level = SLOG2_INFO;      /* keep INFO and more severe */
    cfg.buffer_config[0].buffer_name = "main";
    cfg.buffer_config[0].num_pages = 4;    /* 4 x 4 KB */
    g_ok = (slog2_register(&cfg, &g_buf, 0) == 0);
    if (!g_ok) fprintf(stderr, "[%s] slog2_register failed (is slogger2 running?), stderr only\n", g_name);
}

void log_msg(int level, const char *fmt, ...)
{
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    int sev = level == LOG_LVL_ERR ? SLOG2_ERROR : level == LOG_LVL_WARN ? SLOG2_WARNING : SLOG2_INFO;
    if (g_ok) slog2c(g_buf, 0, (uint8_t)sev, line);
    fprintf(stderr, "[%s] %s\n", g_name, line);   /* also on the console for the demo */
}
#endif
