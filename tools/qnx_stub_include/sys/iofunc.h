/* FAKE stub of <sys/iofunc.h> for Linux syntax checks only. */
#ifndef STUB_SYS_IOFUNC_H
#define STUB_SYS_IOFUNC_H
#include <sys/dispatch.h>
#include <sys/stat.h>
typedef struct _iofunc_attr { mode_t mode; off_t nbytes; uid_t uid; gid_t gid; unsigned flags; } iofunc_attr_t;
typedef struct _iofunc_ocb { iofunc_attr_t *attr; int32_t ioflag; off_t offset; uint16_t sflag; uint16_t flags; } iofunc_ocb_t;
#ifndef RESMGR_OCB_T
#define RESMGR_OCB_T iofunc_ocb_t
#endif
struct _io_connect { uint16_t type; uint16_t subtype; uint32_t file_type; uint16_t reply_max; };
struct _io_read  { uint16_t type; uint16_t combine_len; uint32_t nbytes; uint32_t xtype; uint32_t zero; };
struct _io_write { uint16_t type; uint16_t combine_len; uint32_t nbytes; uint32_t xtype; uint32_t zero; };
struct _io_devctl { uint16_t type; uint16_t combine_len; int32_t dcmd; uint32_t nbytes; int32_t zero; };
struct _io_devctl_reply { uint32_t zero; int32_t ret_val; uint32_t nbytes; int32_t zero2; };
typedef union { struct _io_read i; } io_read_t;
typedef union { struct _io_write i; } io_write_t;
typedef union { struct _io_devctl i; struct _io_devctl_reply o; } io_devctl_t;
typedef struct { unsigned nfuncs; void *open; } resmgr_connect_funcs_t;
typedef struct {
    unsigned nfuncs;
    int (*read)(resmgr_context_t *, io_read_t *, RESMGR_OCB_T *);
    int (*write)(resmgr_context_t *, io_write_t *, RESMGR_OCB_T *);
    int (*devctl)(resmgr_context_t *, io_devctl_t *, RESMGR_OCB_T *);
} resmgr_io_funcs_t;
#define _RESMGR_CONNECT_NFUNCS 8
#define _RESMGR_IO_NFUNCS      32
#define _IO_CONNECT   0x100
#define _IO_XTYPE_MASK 0xff
#define _IO_XTYPE_NONE 0
#define _DEVCTL_DATA(msg) ((void *)(&(msg) + 1))
#define _IO_WRITE_GET_NBYTES(msg) ((msg)->i.nbytes)
void iofunc_func_init(unsigned nconnect, resmgr_connect_funcs_t *connect,
                      unsigned nio, resmgr_io_funcs_t *io);
void iofunc_attr_init(iofunc_attr_t *attr, mode_t mode, iofunc_attr_t *dattr, void *info);
int  iofunc_read_verify(resmgr_context_t *ctp, io_read_t *msg, iofunc_ocb_t *ocb, int *nonblock);
int  iofunc_write_verify(resmgr_context_t *ctp, io_write_t *msg, iofunc_ocb_t *ocb, int *nonblock);
int  iofunc_devctl_default(resmgr_context_t *ctp, io_devctl_t *msg, iofunc_ocb_t *ocb);
int  resmgr_attach(dispatch_t *dpp, resmgr_attr_t *attr, const char *path, int file_type,
                   unsigned flags, const resmgr_connect_funcs_t *connect,
                   const resmgr_io_funcs_t *io, iofunc_attr_t *handle);
#endif
