/* log.h - system logging.
 * QNX:   slog2 (read with `slog2info`, or `slog2info -w` to follow live)
 * Linux: timestamped lines on stderr. */
#ifndef LOG_H
#define LOG_H
enum { LOG_LVL_INFO, LOG_LVL_WARN, LOG_LVL_ERR };
void log_open(const char *name);
void log_msg(int level, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#endif
