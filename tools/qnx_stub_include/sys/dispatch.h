/* FAKE stub of <sys/dispatch.h> for Linux syntax checks only. */
#ifndef STUB_SYS_DISPATCH_H
#define STUB_SYS_DISPATCH_H
#include <sys/neutrino.h>
typedef struct _dispatch dispatch_t;
typedef struct _resmgr_context {
    rcvid_t rcvid; struct _msg_info info; void *msg; int id; size_t msg_max_size;
    long status; size_t offset; size_t size; iov_t iov[1];
} resmgr_context_t;
typedef resmgr_context_t message_context_t;
typedef resmgr_context_t dispatch_context_t;
typedef struct { unsigned flags; unsigned nparts_max; size_t msg_max_size;
                 int (*other_func)(resmgr_context_t *, void *); unsigned reserved[4]; } resmgr_attr_t;
typedef struct _name_attach { dispatch_t *dpp; int chid; int mntid; int zero[2]; } name_attach_t;
#define _FTYPE_ANY 0
#define MSG_FLAG_ALLOC_PULSE  0x01
#define MSG_FLAG_SIDE_CHANNEL 0x02
#define _RESMGR_DEFAULT  (-1)
#define _RESMGR_NOREPLY  (-2)
#define _RESMGR_ERRNO(e) (e)
#define _RESMGR_NPARTS(n) (-((n) + 10))
#define _RESMGR_PTR(ctp, p, n) ((void)(ctp), (void)(p), (void)(n), _RESMGR_NPARTS(1))
#define _IO_SET_READ_NBYTES(ctp, n)  ((ctp)->status = (n))
#define _IO_SET_WRITE_NBYTES(ctp, n) ((ctp)->status = (n))
dispatch_t *dispatch_create(void);
dispatch_context_t *dispatch_context_alloc(dispatch_t *dpp);
dispatch_context_t *dispatch_block(dispatch_context_t *ctp);
int dispatch_handler(dispatch_context_t *ctp);
int pulse_attach(dispatch_t *dpp, int flags, int code,
                 int (*func)(message_context_t *ctp, int code, unsigned flags, void *handle),
                 void *handle);
int message_connect(dispatch_t *dpp, int flags);
name_attach_t *name_attach(dispatch_t *dpp, const char *path, unsigned flags);
int  name_detach(name_attach_t *attach, unsigned flags);
int  name_open(const char *name, int flags);
int  name_close(int coid);
ssize_t resmgr_msgget(resmgr_context_t *ctp, void *msg, size_t size, size_t offset);
#endif
