// The asyncio task queue and Python time.ticks_ms() must use the same clock.
#include "py/runtime.h"
#include "py/mphal.h"
#include <SDL_timer.h>

// Use a monotonic clock even on Windows, where the port reads gettimeofday().
static uint64_t s3lcd_ticks_us(void) {
    uint64_t count = SDL_GetPerformanceCounter();
    uint64_t rate = SDL_GetPerformanceFrequency();
    return count / rate * 1000000 + count % rate * 1000000 / rate;
}

mp_uint_t s3lcd_ticks_cpu(void);
#undef mp_hal_ticks_cpu
#define mp_hal_ticks_cpu() s3lcd_ticks_cpu()
#define mp_hal_ticks_us() s3lcd_ticks_us()
#define mp_hal_ticks_ms() (s3lcd_ticks_us() / 1000)
