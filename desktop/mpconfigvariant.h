// MicroPython 1.29 desktop profile, shared by Unix and MinGW.
#pragma once

#define MICROPY_CONFIG_ROM_LEVEL MICROPY_CONFIG_ROM_LEVEL_EVERYTHING
#define MICROPY_PY_FRAMEBUF (1)
#define MICROPY_PY_RANDOM_EXTRA_FUNCS (1)
#define MICROPY_ENABLE_SCHEDULER (1)
#define MICROPY_PY_ASYNCIO (1)
#define MICROPY_PY_SELECT (1)
#define MICROPY_PY_SYS_SETTRACE (1)
#define MICROPY_PY_WEBSOCKET (1)

// Debug dumps from the regex compiler are not useful for normal scripts.
#define MICROPY_PY_RE_DEBUG (0)

#ifdef _WIN32
#include <stddef.h>

// Use the same Windows entropy source as os.urandom() for the PRNG seed.
void mp_hal_get_random(size_t n, uint8_t *buf);
static inline uint32_t desktop_random_seed(void) {
    uint32_t seed;
    mp_hal_get_random(sizeof(seed), (uint8_t *)&seed);
    return seed;
}
#define MICROPY_PY_RANDOM_SEED_INIT_FUNC (desktop_random_seed())
#else
#include "variants/mpconfigvariant_common.h"
#endif
