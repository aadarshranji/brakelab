/* posix_proto.h - wire format of the Linux stand-in socket (not used on QNX). */
#ifndef POSIX_PROTO_H
#define POSIX_PROTO_H
#include "../core/plant.h"
#define PX_READ_LINE 100
typedef struct { int cmd; double arg; } px_req_t;
typedef struct { int status; plant_state_t st; char line[256]; } px_rep_t;
#endif
