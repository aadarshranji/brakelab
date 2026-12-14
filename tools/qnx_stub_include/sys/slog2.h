/* FAKE stub of <sys/slog2.h> (QNX 8.0 docs: slog2c() lists <sys/slog2.h>) for Linux syntax checks only. */
#ifndef STUB_SLOG2_H
#define STUB_SLOG2_H
#include <stdint.h>
typedef void *slog2_buffer_t;
typedef struct { const char *buffer_name; int num_pages; } slog2_buffer_config_t;
typedef struct {
    int num_buffers; const char *buffer_set_name; uint8_t verbosity_level;
    slog2_buffer_config_t buffer_config[4];
} slog2_buffer_set_config_t;
#define SLOG2_SHUTDOWN 0
#define SLOG2_CRITICAL 1
#define SLOG2_ERROR    2
#define SLOG2_WARNING  3
#define SLOG2_NOTICE   4
#define SLOG2_INFO     5
#define SLOG2_DEBUG1   6
int slog2_register(slog2_buffer_set_config_t *config, slog2_buffer_t *handles, uint32_t flags);
int slog2c(slog2_buffer_t buffer, uint16_t code, uint8_t severity, const char *data);
int slog2f(slog2_buffer_t buffer, uint16_t code, uint8_t severity, const char *format, ...);
#endif
