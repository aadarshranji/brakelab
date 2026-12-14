/* plant_devctl.h - devctl() command numbers for /dev/brakelab/plant (QNX).
 * devctl() is QNX's ioctl. __DIOT = data goes TO the device,
 * __DIOF = data comes FROM the device. The size of the type is encoded in
 * the command number so the kernel knows how many bytes to copy.
 * Docs (QNX 8.0): lib_ref d/devctl.html
 *   int devctl(int filedes, int dcmd, void *dev_data_ptr, size_t n_bytes, int *dev_info_ptr);
 *   returns EOK or an errno value (it does not set errno).
 * resmgr guide topic/messages_HANDLING_devctl.html: the __DIO* data type
 * must be smaller than 16 KB (ours are 8 and ~90 bytes). */
#ifndef PLANT_DEVCTL_H
#define PLANT_DEVCTL_H
#include <devctl.h>
#include "../core/plant.h"

#define DCMD_PLANT_GET_STATE   __DIOF(_DCMD_MISC, 0x01, plant_state_t)
#define DCMD_PLANT_SET_BRAKE   __DIOT(_DCMD_MISC, 0x02, double)
#define DCMD_PLANT_SET_PEDAL   __DIOT(_DCMD_MISC, 0x03, double)
#define DCMD_PLANT_SET_SURFACE __DIOT(_DCMD_MISC, 0x04, double)
#define DCMD_PLANT_RESET       __DIOT(_DCMD_MISC, 0x05, double)
#define DCMD_PLANT_SET_CTRL_INFO __DIOT(_DCMD_MISC, 0x06, double)
#endif
