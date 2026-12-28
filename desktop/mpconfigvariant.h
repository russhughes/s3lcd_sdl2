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
// Use the same Gregorian calendar on both 64-bit ports.
#define MICROPY_TIME_SUPPORT_Y1969_AND_BEFORE (1)
#define MICROPY_TIME_SUPPORT_Y2100_AND_BEYOND (1)
#define MICROPY_PY_TIME_TICKS_PERIOD ((mp_uint_t)1 << 30)

// Debug dumps from the regex compiler are not useful for normal scripts.
#define MICROPY_PY_RE_DEBUG (0)

// Allow board configuration modules to import their usual machine names.
#define S3LCD_DESKTOP_BUSES (1)
#define MICROPY_PY_MACHINE_SPI (1)
#define MICROPY_PY_MACHINE_I2C (1)
extern const struct _mp_obj_type_t s3lcd_pin_type;
extern const struct _mp_obj_fun_builtin_var_t s3lcd_freq_obj;
#define MICROPY_PY_MACHINE_EXTRA_GLOBALS \
    { MP_ROM_QSTR(MP_QSTR_Pin), MP_ROM_PTR(&s3lcd_pin_type) }, \
    { MP_ROM_QSTR(MP_QSTR_freq), MP_ROM_PTR(&s3lcd_freq_obj) },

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
