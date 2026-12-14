/* FAKE stub of <sys/neutrino.h> for Linux syntax checks only. */
#ifndef STUB_SYS_NEUTRINO_H
#define STUB_SYS_NEUTRINO_H
#include <stdint.h>
#include <stddef.h>
#include <sys/types.h>
#include <signal.h>
#include <time.h>
typedef long rcvid_t;                        /* VERIFY: QNX 8 type name */
struct _msg_info { int nd; int srcnd; pid_t pid; int tid; int chid; int scoid; int coid;
                   size_t msglen; size_t srcmsglen; size_t dstmsglen; int priority; };
#include <sys/uio.h>
typedef struct iovec iov_t;
#define SETIOV(iov, addr, len) ((iov)->iov_base = (void *)(addr), (iov)->iov_len = (len))
struct _pulse {
    uint16_t type; uint16_t subtype; int8_t code; uint8_t zero[3];
    union sigval value; int32_t scoid;
};
#define _PULSE_CODE_MINAVAIL   0
#define _PULSE_CODE_MAXAVAIL   127
#define _PULSE_CODE_DISCONNECT (-33)
#define _PULSE_CODE_UNBLOCK    (-32)
#define _NTO_SIDE_CHANNEL      0x40000000
#define _NTO_CHF_PRIVATE       0x0100
#define _NTO_TIMEOUT_RECEIVE   (1 << 3)
#define _NTO_TIMEOUT_SEND      (1 << 2)
#define _NTO_TIMEOUT_REPLY     (1 << 4)
#define SIGEV_PULSE_PRIO_INHERIT (-1)
#define EOK 0
int     ChannelCreate(unsigned flags);
int     ChannelDestroy(int chid);
int     ConnectAttach(uint32_t nd, pid_t pid, int chid, unsigned index, int flags);
int     ConnectDetach(int coid);
rcvid_t MsgReceive(int chid, void *msg, size_t bytes, struct _msg_info *info);
int     MsgReceivePulse(int chid, void *pulse, size_t bytes, struct _msg_info *info);
int     MsgReply(rcvid_t rcvid, long status, const void *msg, size_t bytes);
int     MsgError(rcvid_t rcvid, int error);
long    MsgSend(int coid, const void *smsg, size_t sbytes, void *rmsg, size_t rbytes);
int     MsgSendPulse(int coid, int priority, int code, long value);
int     TimerTimeout(clockid_t id, uint32_t flags, const struct sigevent *notify,
                     const uint64_t *ntime, uint64_t *otime);
uint64_t ClockCycles(void);
#define SIGEV_PULSE_INIT(e, coid, prio, code, val) \
    do { (void)(e); (void)(coid); (void)(prio); (void)(code); (void)(val); } while (0)
#endif
