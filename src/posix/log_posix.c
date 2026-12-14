/* log_posix.c - Linux stand-in for slog2: timestamped lines on stderr. */
#ifndef __QNX__
#include <stdarg.h>
#include <stdio.h>
#include <time.h>
#include "../platform/log.h"

static char g_name[32] = "?";

void log_open(const char *name) { snprintf(g_name, sizeof g_name, "%s", name); }

void log_msg(int level, const char *fmt, ...)
{
    static const char *lv[] = { "INFO", "WARN", "ERR " };
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    struct tm tm;
    localtime_r(&ts.tv_sec, &tm);
    fprintf(stderr, "%02d:%02d:%02d.%03ld %s [%s] ", tm.tm_hour, tm.tm_min, tm.tm_sec,
            ts.tv_nsec / 1000000, lv[level], g_name);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}
#endif
