/* ipc.h - heartbeat pulses from workers to the supervisor.
 * QNX:   server = name_attach("brakelab/supervisor"), client = name_open() +
 *        MsgSendPulse(). Pulses are tiny, never block the sender.
 * Linux: Unix datagram socket stand-in. */
#ifndef IPC_H
#define IPC_H
#define HB_NAME "brakelab/supervisor"
enum { HB_CODE_ABSD = 1, HB_CODE_TELEMD = 2 };

typedef struct hb_server hb_server_t;
int  hb_client_open(const char *name);              /* -1 if server not there */
int  hb_beat(int h, int code, int value);           /* never blocks */
hb_server_t *hb_server_open(const char *name);
/* Wait up to timeout_ms for a pulse. 1 = got one, 0 = timeout/interrupted, -1 = error */
int  hb_server_wait(hb_server_t *s, int timeout_ms, int *code, int *value);
#endif
