// Desktop board setup uses MicroPython's normal SPI and I2C bindings.
// Only the packaged desktop profile supplies these port-level types.
#include "py/runtime.h"

#if defined(S3LCD_DESKTOP_BUSES) && S3LCD_DESKTOP_BUSES
#include <string.h>
#include "py/mperrno.h"
#include "extmod/modmachine.h"

static mp_obj_t s3lcd_machine_bus_make_new(const mp_obj_type_t *type, size_t n_args,
    size_t n_kw, const mp_obj_t *args) {
    return MP_OBJ_FROM_PTR(mp_obj_malloc(mp_obj_base_t, type));
}

static void s3lcd_machine_bus_init(mp_obj_base_t *self, size_t n_args,
    const mp_obj_t *args, mp_map_t *kwargs) {
    // Pins, timing and bus modes only apply on hardware.
}

static void s3lcd_spi_transfer(mp_obj_base_t *self, size_t len, const uint8_t *src, uint8_t *dest) {
    if (dest && len) {
        memset(dest, 0, len);
    }
}

static const mp_machine_spi_p_t s3lcd_spi_protocol = {
    .init = s3lcd_machine_bus_init,
    .transfer = s3lcd_spi_transfer,
};

MP_DEFINE_CONST_OBJ_TYPE(
    machine_spi_type, MP_QSTR_SPI, MP_TYPE_FLAG_NONE,
    make_new, s3lcd_machine_bus_make_new,
    protocol, &s3lcd_spi_protocol,
    locals_dict, &mp_machine_spi_locals_dict);

static int s3lcd_i2c_transfer(mp_obj_base_t *self, uint16_t addr, size_t count,
    mp_machine_i2c_buf_t *buffers, unsigned int flags) {
    // scan() uses an empty write to probe each address. No devices are attached.
    if (!(flags & MP_MACHINE_I2C_FLAG_READ) && count == 1 && !buffers[0].len) {
        return -MP_ENODEV;
    }
    size_t written = 0;
    for (size_t i = 0; i < count; ++i) {
        if (flags & MP_MACHINE_I2C_FLAG_READ) {
            if (buffers[i].len) {
                memset(buffers[i].buf, 0, buffers[i].len);
            }
        } else {
            written += buffers[i].len;
        }
    }
    return written;
}

static const mp_machine_i2c_p_t s3lcd_i2c_protocol = {
    .init = s3lcd_machine_bus_init,
    .transfer = s3lcd_i2c_transfer,
};

MP_DEFINE_CONST_OBJ_TYPE(
    machine_i2c_type, MP_QSTR_I2C, MP_TYPE_FLAG_NONE,
    make_new, s3lcd_machine_bus_make_new,
    protocol, &s3lcd_i2c_protocol,
    locals_dict, &mp_machine_i2c_locals_dict);
#endif
