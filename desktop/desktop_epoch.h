// Both time and LittleFS expect the HAL clock to use the configured epoch.
// LittleFS converts it back to Unix nanoseconds for on-disk storage.
#pragma once
#include "py/mphal.h"
#include "shared/timeutils/timeutils.h"

static inline uint64_t s3lcd_time_ns(void) {
    uint64_t ns = mp_hal_time_ns() - TIMEUTILS_SECONDS_1970_TO_2000 * 1000000000ULL;
    return ns - ns % 1000; // ESP32-S3 wall clock resolution is one microsecond.
}

#define mp_hal_time_ns() s3lcd_time_ns()
