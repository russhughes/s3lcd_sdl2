// Port hooks included by MicroPython's extmod/modtime.c on Linux and Windows.
#include "desktop_epoch.h"

static mp_timestamp_t s3lcd_time_seconds(void) {
    return (mp_timestamp_t)(mp_hal_time_ns() / 1000000000ULL);
}

static mp_obj_t mp_time_time_get(void) {
    return timeutils_obj_from_timestamp(s3lcd_time_seconds());
}

static void mp_time_localtime_get(timeutils_struct_time_t *tm) {
    timeutils_seconds_since_epoch_to_struct_time(s3lcd_time_seconds(), tm);
}

// Double-precision ports normally accept fractional timestamps. ESP32 requires integers.
#define timeutils_obj_get_timestamp(value) mp_obj_get_ll(value)

// Measure the full delay on the same monotonic clock as ticks_us(). Event
// waits may return early, so recheck elapsed time after every wakeup.
static void s3lcd_delay_us(uint64_t us) {
    uint64_t start = s3lcd_ticks_us();
    for (;;) {
        uint64_t elapsed = s3lcd_ticks_us() - start;
        if (elapsed >= us) {
            return;
        }
        if (us - elapsed >= 1000) {
            mp_event_wait_ms(1);
        }
        #ifndef _WIN32
        else {
            mp_hal_delay_us(us - elapsed);
        }
        #endif
        // MinGW truncates usleep to milliseconds. Spin only for the remainder.
    }
}

static void s3lcd_delay_ms(mp_uint_t ms) {
    if (ms > UINT64_MAX / 1000) {
        mp_raise_msg(&mp_type_OverflowError, MP_ERROR_TEXT("delay too long"));
    }
    mp_event_handle_nowait();
    s3lcd_delay_us(ms * 1000ULL);
}

static void mp_time_sleep(mp_obj_t seconds) {
    mp_float_t ms = 1000 * mp_obj_get_float(seconds);
    if (ms >= (mp_float_t)UINT64_MAX) {
        mp_raise_msg(&mp_type_OverflowError, MP_ERROR_TEXT("delay too long"));
    }
    if (ms >= 0) {
        s3lcd_delay_ms((mp_uint_t)ms);
    }
}

#define mp_hal_delay_ms(ms) s3lcd_delay_ms(ms)
#define mp_hal_delay_us(us) s3lcd_delay_us(us)
