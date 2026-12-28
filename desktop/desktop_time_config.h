// Select MicroPython's embedded time implementation for extmod/modtime.c.
#pragma once
#include "mpconfigport.h"

#undef MICROPY_EPOCH_IS_1970
#define MICROPY_EPOCH_IS_1970 (0)
#define MICROPY_PY_TIME_GMTIME_LOCALTIME_MKTIME (1)
#undef MICROPY_PY_TIME_INCLUDEFILE
#define MICROPY_PY_TIME_INCLUDEFILE "desktop_time.h"
