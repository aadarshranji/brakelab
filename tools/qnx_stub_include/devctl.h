/* FAKE stub of <devctl.h> for Linux syntax checks only. */
#ifndef STUB_DEVCTL_H
#define STUB_DEVCTL_H
#include <stddef.h>
#define _DCMD_MISC 0x0500
#define __DIOF(cls, cmd, type)  ((int)(0x40000000 | (sizeof(type) << 16) | (cls) | (cmd)))
#define __DIOT(cls, cmd, type)  ((int)(0x80000000u | (sizeof(type) << 16) | (cls) | (cmd)))
#define __DIOTF(cls, cmd, type) ((int)(0xC0000000u | (sizeof(type) << 16) | (cls) | (cmd)))
int devctl(int fd, int dcmd, void *data, size_t nbytes, int *info);
#endif
