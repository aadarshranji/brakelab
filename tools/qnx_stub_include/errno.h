/* FAKE stub: QNX's <errno.h> also defines EOK (= 0). */
#include_next <errno.h>
#ifndef EOK
#define EOK 0
#endif
