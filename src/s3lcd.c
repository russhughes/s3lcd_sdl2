/*
 * Modifications and additions Copyright (c) 2020-2023 Russ Hughes
 *
 * This file licensed under the MIT License and incorporates work covered by
 * the following copyright and permission notice:
 *
 * The MIT License (MIT)
 *
 * Copyright (c) 2019 Ivan Belokobylskiy
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>

#ifdef NO_QSTR

typedef struct SDL_Window SDL_Window;
typedef struct SDL_Renderer SDL_Renderer;

#else

#include <SDL.h>

#endif

#include "py/obj.h"
#include "py/objstr.h"
#include "py/objmodule.h"
#include "py/runtime.h"
#include "py/builtin.h"
#include "py/mphal.h"
#include "py/mperrno.h"
#include "extmod/virtpin.h" // Contains mp_pin_p_t definitions

#include "mpfile.h"
#include "s3lcd.h"

#include "jpg/tjpgd565.h"

#define PNGLE_NO_GAMMA_CORRECTION
#include "png/pngle.h"
#include "pngenc/pngenc.h"

#define TAG "S3LCD"

#define UNUSED(x) (void)(x)
#define _swap_bytes(val) (((val >> 8) | (val << 8)) & 0xFFFF)
#define _swap_int16_t(a, b) \
        {                       \
            int16_t t = a;      \
            a = b;              \
            b = t;              \
        }

#define ABS(N) (((N) < 0) ? (-(N)) : (N))
#define mp_hal_delay_ms(delay) (mp_hal_delay_us(delay * 1000))

// MP_PI is not always defined in MicroPython
#ifndef MP_PI
#define MP_PI MICROPY_FLOAT_CONST(3.14159265358979323846)
#endif
#define RADIANS (MP_PI / MICROPY_FLOAT_CONST(180.0))
#define DEGREES (MICROPY_FLOAT_CONST(180.0) / MP_PI)

// Global count of pins that have active key or mouse bindings.
static int s3lcd_active_pin_bind_count = 0;

// Mouse motion capture (kept even when motion events are dropped)
static int s3lcd_mouse_x = 0;               // Current x position of the mouse
static int s3lcd_mouse_y = 0;               // Current y position of the mouse
static uint32_t s3lcd_mouse_buttons = 0;    // Current state of mouse buttons

static void s3lcd_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind) {
    (void)kind;
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_printf(print, "<s3lcd width=%u, height=%u>", self->width, self->height);
}

static uint16_t color565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)((r & 0xF8) << 8) | ((g & 0xFC) << 3) | ((b & 0xF8) >> 3);
}

#include "s3lcd_pixels.h"
#include "py/nlr.h"
#define MARK_DIRTY(...) ((void)0)

static s3lcd_obj_t *drawing_display(mp_obj_t obj) {
    return MP_OBJ_TO_PTR(obj);
}

#define OPTIONAL_ARG(arg_num, arg_type, arg_obj_get, arg_name, arg_default)     \
        arg_type arg_name = arg_default;                                        \
        if (n_args > arg_num) {                                                 \
            arg_name = arg_obj_get(args[arg_num]);                      \
        }


static void _setpixel(s3lcd_obj_t *self, uint16_t x, uint16_t y, uint16_t color, uint8_t alpha) {
    if ((x < self->width) && (y < self->height)) {
        uint16_t *b = self->frame_buffer + y * self->width + x;
        if (alpha < 255) {
            color = alpha_blend_565(color, *b, alpha);
        }
        *b = color;
    }
}

static void _fill(s3lcd_obj_t *self, uint16_t color) {
    uint16_t *b = self->frame_buffer;
    for (size_t i = 0; i < self->width * self->height; ++i) {
        *b++ = color;
    }
}

static void _fill_rect(s3lcd_obj_t *self, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color, uint8_t alpha) {

    if (x >= self->width || (y >= self->height)) {
        return;
    }

    if (x + w > self->width) {
        w = self->width - x;
    }
    if (y + h > self->height) {
        h = self->height - y;
    }

    uint16_t *b = self->frame_buffer + y * self->width + x;
    if (alpha == 255) {
        while (h--) {
            for (size_t ww = w; ww; --ww) {
                *b++ = color;
            }
            b += self->width - w;
        }
    } else {
        while (h--) {
            for (size_t ww = w; ww; --ww) {
                *b = alpha_blend_565(color, *b, alpha);
                b++;
            }
            b += self->width - w;
        }
    }
}

static int mod(int x, int m) {
    int r = x % m;
    return (r < 0) ? r + m : r;
}

void draw_pixel(s3lcd_obj_t *self, int16_t x, int16_t y, uint16_t color, uint8_t alpha) {
    if ((self->options & OPTIONS_WRAP)) {
        if ((self->options & OPTIONS_WRAP_H) && ((x >= self->width) || (x < 0))) {
            x = mod(x, self->width);
        }
        if ((self->options & OPTIONS_WRAP_V) && ((y >= self->height) || (y < 0))) {
            y = mod(y, self->height);
        }
    }
    _setpixel(self, x, y, color, alpha);
}

void fast_hline(s3lcd_obj_t *self, int16_t x, int16_t y, int16_t w, uint16_t color, uint8_t alpha) {
    if ((self->options & OPTIONS_WRAP) == 0) {
        if (y >= 0 && self->width > x && self->height > y) {
            if (0 > x) {
                w += x;
                x = 0;
            }

            if (self->width < x + w) {
                w = self->width - x;
            }

            if (w > 0) {
                _fill_rect(self, x, y, w, 1, color, alpha);
            }
        }
    } else {
        for (int d = 0; d < w; d++) {
            draw_pixel(self, x + d, y, color, alpha);
        }
    }
}

static void fast_vline(s3lcd_obj_t *self, int16_t x, int16_t y, int16_t h, uint16_t color, uint8_t alpha) {
    if ((self->options & OPTIONS_WRAP) == 0) {
        if (x >= 0 && self->width > x && self->height > y) {
            if (0 > y) {
                h += y;
                y = 0;
            }

            if (self->height < y + h) {
                h = self->height - y;
            }

            if (h > 0) {
                _fill_rect(self, x, y, 1, h, color, alpha);
            }
        }
    } else {
        for (int d = 0; d < h; d++) {
            draw_pixel(self, x, y + d, color, alpha);
        }
    }
}

///
/// ###  s3lcd(width, height, reset, rotations, rotation, options)
///
///     * **Required Parameters:**
///         * ``width``: width of the display
///         * ``height``: height of the display
///
///     * **optional keyword parameters:**
///         * ``x``: x coordinate of the display
///         * ``y``: y coordinate of the display
///         * ``x_scale``: x scale factor
///         * ``y_scale``: y scale factor
///         * ``title``: window title
///         * ``window_flags``: SDL window flags
///         * ``render_flags``: SDL render flags
///         * ``options``: options

/// #### .init()
/// Initialize the display, This method must be called before any other methods.

static void release_window(s3lcd_obj_t *self) {
    if (self->pad) SDL_GameControllerClose(self->pad);
    if (self->input) SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
    if (self->texture) SDL_DestroyTexture(self->texture);
    if (self->renderer) SDL_DestroyRenderer(self->renderer);
    if (self->win) SDL_DestroyWindow(self->win);
    self->input = false;
    self->pad = NULL;
    self->texture = NULL;
    self->renderer = NULL;
    self->win = NULL;
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

static mp_obj_t s3lcd_init(mp_obj_t obj) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(obj);
    if (self->win) mp_raise_ValueError(MP_ERROR_TEXT("already initialized"));
    SDL_SetMainReady();
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("SDL video: %s"), SDL_GetError());
    }
    self->closed = false;
    self->auto_poll_events = true;
    self->win = SDL_CreateWindow(self->title, self->x, self->y, self->width * self->x_scale,
        self->height * self->y_scale, self->window_flags);
    if (self->win) self->renderer = SDL_CreateRenderer(self->win, -1, self->render_flags);
    if (self->renderer) {
        self->texture = SDL_CreateTexture(self->renderer, SDL_PIXELFORMAT_RGB565,
            SDL_TEXTUREACCESS_STREAMING, self->width, self->height);
    }
    if (!self->texture) {
        char reason[256];
        SDL_strlcpy(reason, SDL_GetError(), sizeof(reason));
        release_window(self);
        mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("SDL window: %s"), reason);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_init_obj, s3lcd_init);

/// #### .reset()
/// Reset the display.

static mp_obj_t s3lcd_reset(mp_obj_t self_in) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(self_in);
    UNUSED(self);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_reset_obj, s3lcd_reset);

/// #### .fill_rect(`x`, `y`, `w`, `h`, `color`. `alpha`)
/// Draw a filled rectangle.
///
///     * **Required Parameters:**
///         * ``x``: x position of the top left corner
///         * ``y``: y position of the top left corner
///         * ``w``: width
///         * ``h``: height
///
///     * **Optional Parameters:**
///         * ``color``: color of the rectangle
///         * ``alpha``: alpha value of the rectangle

static mp_obj_t s3lcd_fill_rect(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_int_t x = mp_obj_get_int(args[1]);
    mp_int_t y = mp_obj_get_int(args[2]);
    mp_int_t w = mp_obj_get_int(args[3]);
    mp_int_t h = mp_obj_get_int(args[4]);
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(6, mp_int_t, mp_obj_get_int, alpha, 255)

    _fill_rect(self, x, y, w, h, color, alpha);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_fill_rect_obj, 5, 7, s3lcd_fill_rect);


///
/// .clear({value})
/// Repeat the low byte of value in both bytes of each RGB565 pixel.
/// optional parameters:
/// -- value defaults to 0x00 (black)
///

static mp_obj_t s3lcd_clear(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    OPTIONAL_ARG(1, mp_int_t, mp_obj_get_int, color, BLACK)
    MARK_DIRTY(self, 0, 0, self->width, self->height);
    memset(self->frame_buffer, color & 0xff , self->frame_buffer_size);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_clear_obj, 1, 3, s3lcd_clear);


///
/// .fill({color, alpha})
/// Fill the screen with the given color. Alpha 0 leaves pixels unchanged.
/// optional parameters:
/// -- color defaults to BLACK
/// -- alpha defaults to 255
///

static mp_obj_t s3lcd_fill(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    OPTIONAL_ARG(1, mp_int_t, mp_obj_get_int, color, BLACK)
    OPTIONAL_ARG(2, uint8_t, mp_obj_get_int, alpha, 255)

    if (alpha == 255) {
        _fill(self, color);
    } else if (alpha) {
        _fill_rect(self, 0, 0, self->width, self->height, color, alpha);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_fill_obj, 1, 3, s3lcd_fill);


///
/// .pixel(x, y{, color, alpha})
/// Draw a pixel at the given coordinates.
/// required parameters:
/// -- x: x coordinate of the pixel
/// -- y: y coordinate of the pixel
/// optional parameters:
/// -- color defaults to WHITE
/// -- alpha defaults to 255
///

static mp_obj_t s3lcd_pixel(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_int_t x = mp_obj_get_int(args[1]);
    mp_int_t y = mp_obj_get_int(args[2]);
    OPTIONAL_ARG(3, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, alpha, 255)

    draw_pixel(self, x, y, color, alpha);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_pixel_obj, 3, 5, s3lcd_pixel);


static void line(s3lcd_obj_t *self, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t color, uint8_t alpha) {
    bool steep = ABS(y1 - y0) > ABS(x1 - x0);
    if (steep) {
        _swap_int16_t(x0, y0);
        _swap_int16_t(x1, y1);
    }

    if (x0 > x1) {
        _swap_int16_t(x0, x1);
        _swap_int16_t(y0, y1);
    }

    int16_t dx = x1 - x0, dy = ABS(y1 - y0);
    int16_t err = dx >> 1, ystep = -1, xs = x0, dlen = 0;

    if (y0 < y1) {
        ystep = 1;
    }

    // Split into steep and not steep for FastH/V separation
    if (steep) {
        for (; x0 <= x1; x0++) {
            dlen++;
            err -= dy;
            if (err < 0) {
                err += dx;
                if (dlen == 1) {
                    draw_pixel(self, y0, xs, color, alpha);
                } else {
                    fast_vline(self, y0, xs, dlen, color, alpha);
                }
                dlen = 0;
                y0 += ystep;
                xs = x0 + 1;
            }
        }
        if (dlen) {
            fast_vline(self, y0, xs, dlen, color, alpha);
        }
    } else {
        for (; x0 <= x1; x0++) {
            dlen++;
            err -= dy;
            if (err < 0) {
                err += dx;
                if (dlen == 1) {
                    draw_pixel(self, xs, y0, color, alpha);
                } else {
                    fast_hline(self, xs, y0, dlen, color, alpha);
                }
                dlen = 0;
                y0 += ystep;
                xs = x0 + 1;
            }
        }
        if (dlen) {
            fast_hline(self, xs, y0, dlen, color, alpha);
        }
    }
}

///
/// .line(x0, y0, x1, y1{, color, alpha})
/// Draw a line from (x0, y0) to (x1, y1).
/// required parameters:
/// -- x0: x coordinate of the start of the line
/// -- y0: y coordinate of the start of the line
/// -- x1: x coordinate of the end of the line
/// -- y1: y coordinate of the end of the line
/// optional parameters:
/// -- color defaults to WHITE
/// -- alpha defaults to 255
///

static mp_obj_t s3lcd_line(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_int_t x0 = mp_obj_get_int(args[1]);
    mp_int_t y0 = mp_obj_get_int(args[2]);
    mp_int_t x1 = mp_obj_get_int(args[3]);
    mp_int_t y1 = mp_obj_get_int(args[4]);
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(6, mp_int_t, mp_obj_get_int, alpha, 255)

    line(self, x0, y0, x1, y1, color, alpha);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_line_obj, 5, 7, s3lcd_line);

static void blit_rgb565(s3lcd_obj_t *self, const mp_buffer_info_t *buf, int x, int y,
    int width, int height, uint8_t alpha) {
    if (width <= 0 || height <= 0 || (size_t)width > buf->len / 2 / height) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid dimensions or short RGB565 buffer"));
    }
    pixel_clip_t c;
    if (alpha && clip_pixels(&c, self->width, self->height, x, y, width, height)) {
        MARK_DIRTY(self, c.x, c.y, c.w, c.h);
        copy_pixels(self->frame_buffer, self->width, buf->buf, width, &c, alpha);
    }
}

///
/// .blit_buffer(buffer, x, y, width, height {,alpha})
/// Clip an RGB565 image to the screen. Supply the complete source, even when clipped.
/// required parameters:
/// -- buffer: a buffer object containing the image data
/// -- x: x coordinate of the top left corner of the image
/// -- y: y coordinate of the top left corner of the image
/// -- width: width of the image
/// -- height: height of the image
/// optional parameters:
/// -- alpha defaults to 255
///

static mp_obj_t s3lcd_blit_buffer(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_buffer_info_t buf_info;
    mp_get_buffer_raise(args[1], &buf_info, MP_BUFFER_READ);
    mp_int_t x = mp_obj_get_int(args[2]);
    mp_int_t y = mp_obj_get_int(args[3]);
    mp_int_t w = mp_obj_get_int(args[4]);
    mp_int_t h = mp_obj_get_int(args[5]);
    OPTIONAL_ARG(6, mp_int_t, mp_obj_get_int, alpha, 255)

    blit_rgb565(self, &buf_info, x, y, w, h, alpha);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_blit_buffer_obj, 6, 7, s3lcd_blit_buffer);

///
/// .draw(font, string|int, x, y {, color, scale, alpha})
/// Draw a string or a single character.
/// required parameters:
/// -- font: a font module
/// -- string: a string or a single character
/// -- x: x coordinate of the top left corner of the string
/// -- y: y coordinate of the top left corner of the string
/// optional parameters:
/// -- color defaults to WHITE
/// -- scale defaults to 1
/// -- alpha defaults to 255
///

static mp_obj_t s3lcd_draw(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    char single_char_s[] = {0, 0};
    const char *s;

    mp_obj_module_t *hershey = MP_OBJ_TO_PTR(args[1]);

    if (mp_obj_is_int(args[2])) {
        mp_int_t c = mp_obj_get_int(args[2]);
        single_char_s[0] = c & 0xff;
        s = single_char_s;
    } else {
        s = mp_obj_str_get_str(args[2]);
    }

    mp_int_t x = mp_obj_get_int(args[3]);
    mp_int_t y = mp_obj_get_int(args[4]);
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, color, WHITE)

    mp_float_t scale = 1.0;
    if (n_args > 6) {
        if (mp_obj_is_float(args[6])) {
            scale = mp_obj_float_get(args[6]);
        }
        if (mp_obj_is_int(args[6])) {
            scale = (mp_float_t)mp_obj_get_int(args[6]);
        }
    }

    OPTIONAL_ARG(7, mp_int_t, mp_obj_get_int, alpha, 255)

    mp_obj_dict_t *dict = MP_OBJ_TO_PTR(hershey->globals);
    mp_obj_t *index_data_buff = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_INDEX));
    mp_buffer_info_t index_bufinfo;
    mp_get_buffer_raise(index_data_buff, &index_bufinfo, MP_BUFFER_READ);
    uint8_t *index = index_bufinfo.buf;

    mp_obj_t *font_data_buff = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_FONT));
    mp_buffer_info_t font_bufinfo;
    mp_get_buffer_raise(font_data_buff, &font_bufinfo, MP_BUFFER_READ);
    int8_t *font = font_bufinfo.buf;

    int16_t from_x = x;
    int16_t from_y = y;
    int16_t to_x = x;
    int16_t to_y = y;
    int16_t pos_x = x;
    int16_t pos_y = y;
    bool penup = true;
    unsigned char c;
    int16_t ii;

    while ((c = *s++)) {
        if (c >= 32 && c <= 127) {
            ii = (c - 32) * 2;

            int16_t offset = index[ii] | (index[ii + 1] << 8);
            int16_t length = font[offset++];
            int16_t left = (int)(scale * (font[offset++] - 0x52) + 0.5);
            int16_t right = (int)(scale * (font[offset++] - 0x52) + 0.5);
            int16_t width = right - left;

            if (length) {
                int16_t i;
                for (i = 0; i < length; i++) {
                    if (font[offset] == ' ') {
                        offset += 2;
                        penup = true;
                        continue;
                    }

                    int16_t vector_x = (int)(scale * (font[offset++] - 0x52) + 0.5);
                    int16_t vector_y = (int)(scale * (font[offset++] - 0x52) + 0.5);

                    if (!i || penup) {
                        from_x = pos_x + vector_x - left;
                        from_y = pos_y + vector_y;
                    } else {
                        to_x = pos_x + vector_x - left;
                        to_y = pos_y + vector_y;

                        line(self, from_x, from_y, to_x, to_y, color, alpha);
                        from_x = to_x;
                        from_y = to_y;
                    }
                    penup = false;
                }
            }
            pos_x += width;
        }
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_draw_obj, 5, 8, s3lcd_draw);

///
/// .draw_len(font, string|int {, scale})
/// Returns the width of the string in pixels if drawn with the given font and scale (default 1).
/// required parameters:
/// -- font: a font module
/// -- string: a string or a single character
/// optional parameters:
/// -- scale: scale of the string (default 1)
///

static mp_obj_t s3lcd_draw_len(size_t n_args, const mp_obj_t *args) {
    char single_char_s[] = {0, 0};
    const char *s;

    mp_obj_module_t *hershey = MP_OBJ_TO_PTR(args[1]);

    if (mp_obj_is_int(args[2])) {
        mp_int_t c = mp_obj_get_int(args[2]);
        single_char_s[0] = c & 0xff;
        s = single_char_s;
    } else {
        s = mp_obj_str_get_str(args[2]);
    }

    mp_float_t scale = 1.0;
    if (n_args > 3) {
        if (mp_obj_is_float(args[3])) {
            scale = mp_obj_float_get(args[3]);
        }
        if (mp_obj_is_int(args[3])) {
            scale = (mp_float_t)mp_obj_get_int(args[3]);
        }
    }

    mp_obj_dict_t *dict = MP_OBJ_TO_PTR(hershey->globals);
    mp_obj_t *index_data_buff = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_INDEX));
    mp_buffer_info_t index_bufinfo;
    mp_get_buffer_raise(index_data_buff, &index_bufinfo, MP_BUFFER_READ);
    uint8_t *index = index_bufinfo.buf;

    mp_obj_t *font_data_buff = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_FONT));
    mp_buffer_info_t font_bufinfo;
    mp_get_buffer_raise(font_data_buff, &font_bufinfo, MP_BUFFER_READ);
    int8_t *font = font_bufinfo.buf;

    int16_t print_width = 0;
    unsigned char c;
    int16_t ii;

    while ((c = *s++)) {
        if (c >= 32 && c <= 127) {
            ii = (c - 32) * 2;

            int16_t offset = (index[ii] | (index[ii + 1] << 8)) + 1;
            int16_t left = font[offset++] - 0x52;
            int16_t right = font[offset++] - 0x52;
            int16_t width = right - left;
            print_width += width;
        }
    }
    return mp_obj_new_int((int)(print_width * scale + 0.5));
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_draw_len_obj, 3, 4, s3lcd_draw_len);

static mp_obj_dict_t *font_dict(mp_obj_t obj) {
    if (!mp_obj_is_type(obj, &mp_type_module)) {
        mp_raise_TypeError(MP_ERROR_TEXT("expected font module"));
    }
    mp_obj_module_t *font = MP_OBJ_TO_PTR(obj);
    return font->globals;
}

static void draw_glyph(s3lcd_obj_t *self, int x, int y, int width, int height,
    const uint8_t *data, size_t offset, int bpp, int fg, int bg, uint8_t alpha) {
    pixel_clip_t c;
    if (alpha && clip_pixels(&c, self->width, self->height, x, y, width, height)) {
        MARK_DIRTY(self, c.x, c.y, c.w, c.h);
        glyph_pixels(self->frame_buffer, self->width, &c, data, width, offset, bpp, fg, bg, alpha);
    }
}

static mp_obj_t dict_lookup(mp_obj_t self_in, mp_obj_t index) {
    mp_obj_dict_t *self = MP_OBJ_TO_PTR(self_in);
    mp_map_elem_t *elem = mp_map_lookup(&self->map, index, MP_MAP_LOOKUP);
    if (elem) {
        return elem->value;
    }
    return mp_const_none;
}

///
/// .write_len(font, string)
/// return the width in pixels of the string or character if written with a font.
/// required parameters:
/// -- font: a font module
/// -- string: a string or a single character
///

static mp_obj_t s3lcd_write_len(size_t n_args, const mp_obj_t *args) {
    mp_obj_dict_t *dict = font_dict(args[1]);
    mp_obj_t widths_data_buff = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_WIDTHS));
    mp_buffer_info_t widths_bufinfo;
    mp_get_buffer_raise(widths_data_buff, &widths_bufinfo, MP_BUFFER_READ);
    const uint8_t *widths_data = widths_bufinfo.buf;

    size_t print_width = 0;

    mp_obj_t map_obj = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_MAP));
    size_t map_len, str_len;
    const byte *map_data = (const byte *)mp_obj_str_get_data(map_obj, &map_len);
    const byte *str_data = (const byte *)mp_obj_str_get_data(args[2], &str_len);
    const byte *s = str_data, *top = str_data + str_len;

    while (s < top) {
        unichar ch;
        ch = utf8_get_char(s);
        s = utf8_next_char(s);

        const byte *map_s = map_data, *map_top = map_data + map_len;
        size_t char_index = 0;

        while (map_s < map_top) {
            unichar map_ch;
            map_ch = utf8_get_char(map_s);
            map_s = utf8_next_char(map_s);

            if (ch == map_ch) {
                if (char_index >= widths_bufinfo.len) {
                    mp_raise_ValueError(MP_ERROR_TEXT("short font widths"));
                }
                print_width += widths_data[char_index];
                break;
            }
            char_index++;
        }
    }
    return mp_obj_new_int(print_width);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_write_len_obj, 3, 3, s3lcd_write_len);

///
/// .write(font, s, x, y {, fg, bg, alpha})
/// Draw clipped glyphs and return the full advance, including clipped pixels.
/// required parameters:
/// -- font: a font module
/// -- s: a string or a single character
/// -- x: the x position of the string or character
/// -- y: the y position of the string or character
/// optional parameters:
/// -- fg: the foreground color of the string or character
/// -- bg: the background color of the string or character
/// -- alpha: opacity from 0 (unchanged) to 255 (opaque)
///

static mp_obj_t s3lcd_write(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_obj_dict_t *dict = font_dict(args[1]);

    mp_int_t x = mp_obj_get_int(args[3]);
    mp_int_t y = mp_obj_get_int(args[4]);
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, fg_color, WHITE)
    OPTIONAL_ARG(6, mp_int_t, mp_obj_get_int, bg_color, BLACK)
    OPTIONAL_ARG(7, mp_int_t, mp_obj_get_int, alpha, 255)

    const mp_int_t bpp = mp_obj_get_int(mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_BPP)));
    const mp_int_t height = mp_obj_get_int(mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_HEIGHT)));
    const mp_int_t offset_width = mp_obj_get_int(mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_OFFSET_WIDTH)));

    mp_obj_t widths_data_buff = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_WIDTHS));
    mp_buffer_info_t widths_bufinfo;
    mp_get_buffer_raise(widths_data_buff, &widths_bufinfo, MP_BUFFER_READ);
    const uint8_t *widths_data = widths_bufinfo.buf;

    mp_obj_t offsets_data_buff = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_OFFSETS));
    mp_buffer_info_t offsets_bufinfo;
    mp_get_buffer_raise(offsets_data_buff, &offsets_bufinfo, MP_BUFFER_READ);
    const uint8_t *offsets_data = offsets_bufinfo.buf;

    mp_obj_t bitmaps_data_buff = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_BITMAPS));
    mp_buffer_info_t bitmaps_bufinfo;
    mp_get_buffer_raise(bitmaps_data_buff, &bitmaps_bufinfo, MP_BUFFER_READ);
    if (offset_width < 1 || offset_width > 3 || height <= 0 || height > UINT16_MAX || bpp < 1 || bpp > 8) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid font dimensions"));
    }

    size_t print_width = 0;
    mp_obj_t map_obj = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_MAP));
    size_t map_len, str_len;
    const byte *map_data = (const byte *)mp_obj_str_get_data(map_obj, &map_len);
    const byte *str_data = (const byte *)mp_obj_str_get_data(args[2], &str_len);
    const byte *s = str_data, *top = str_data + str_len;
    while (s < top) {
        unichar ch;
        ch = utf8_get_char(s);
        s = utf8_next_char(s);

        const byte *map_s = map_data, *map_top = map_data + map_len;
        size_t char_index = 0;

        while (map_s < map_top) {
            unichar map_ch;
            map_ch = utf8_get_char(map_s);
            map_s = utf8_next_char(map_s);

            if (ch == map_ch) {
                if (char_index >= widths_bufinfo.len || char_index >= offsets_bufinfo.len / offset_width) {
                    mp_raise_ValueError(MP_ERROR_TEXT("short font table"));
                }
                int width = widths_data[char_index];
                size_t offset = 0;
                for (int i = 0; i < offset_width; i++) {
                    offset = (offset << 8) | offsets_data[char_index * offset_width + i];
                }
                if ((offset + (size_t)width * height * bpp + 7) / 8 > bitmaps_bufinfo.len) {
                    mp_raise_ValueError(MP_ERROR_TEXT("short glyph data"));
                }
                if (x < self->width) {
                    draw_glyph(self, x, y, width, height, bitmaps_bufinfo.buf, offset,
                        bpp, (uint16_t)fg_color, bg_color, alpha);
                    x += width;
                }
                print_width += width;
                break;
            }
            char_index++;
        }
    }
    return mp_obj_new_int(print_width);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_write_obj, 5, 8, s3lcd_write);

///
/// .bitmap(bitmap, x, y {, alpha})
/// required parameters:
/// -- bitmap: (RGB565 buffer, width, height). Supply the full source even when clipped.
/// -- x: x position
/// -- y: y position
/// optional parameters:
/// -- alpha: alpha value (0-255)
///

static mp_obj_t s3lcd_bitmap_from_tuple(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_obj_t *bitmap_tuple = NULL;
    size_t bitmap_tuple_len = 0;
    mp_obj_tuple_get(args[1], &bitmap_tuple_len, &bitmap_tuple);
    if (bitmap_tuple_len != 3) {
        mp_raise_ValueError(MP_ERROR_TEXT("bitmap tuple must have 3 elements"));
    }

    mp_int_t x = mp_obj_get_int(args[2]);
    mp_int_t y = mp_obj_get_int(args[3]);

    mp_buffer_info_t bufinfo;
    mp_get_buffer_raise(bitmap_tuple[0], &bufinfo, MP_BUFFER_READ);

    mp_int_t width = mp_obj_get_int(bitmap_tuple[1]);
    mp_int_t height = mp_obj_get_int(bitmap_tuple[2]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, alpha, 255)

    blit_rgb565(self, &bufinfo, x, y, width, height, alpha);
    return mp_const_none;
}

///
/// .bitmap(bitmap, x, y {, index, alpha})
/// Draw a clipped indexed image. Palette bytes are swapped before blending.
/// required parameters:
/// -- x: x position
/// -- y: y position
/// optional parameters:
/// -- index: zero-based sprite index (default 0, invalid indices raise OSError)
/// -- alpha: alpha value (0-255)
///

static mp_obj_t s3lcd_bitmap_from_module(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_obj_module_t *bitmap = MP_OBJ_TO_PTR(args[1]);
    mp_int_t x = mp_obj_get_int(args[2]);
    mp_int_t y = mp_obj_get_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, idx, 0)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)

    mp_obj_dict_t *dict = MP_OBJ_TO_PTR(bitmap->globals);
    const mp_int_t height = mp_obj_get_int(mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_HEIGHT)));
    const mp_int_t width = mp_obj_get_int(mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_WIDTH)));
    const mp_int_t bpp = mp_obj_get_int(mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_BPP)));
    mp_obj_t palette_arg = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_PALETTE));
    mp_obj_t *palette = NULL;
    size_t palette_len = 0;

    mp_obj_t count = dict_lookup(bitmap->globals, MP_OBJ_NEW_QSTR(MP_QSTR_BITMAPS));
    mp_int_t bitmaps = count == mp_const_none ? 1 : mp_obj_get_int(count);
    if (idx < 0 || idx >= bitmaps) {
        mp_raise_msg(&mp_type_OSError, MP_ERROR_TEXT("index out of range"));
    }

    mp_obj_get_array(palette_arg, &palette_len, &palette);

    mp_obj_t *bitmap_data_buff = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_BITMAP));
    mp_buffer_info_t bufinfo;

    mp_get_buffer_raise(bitmap_data_buff, &bufinfo, MP_BUFFER_READ);
    if (width <= 0 || height <= 0 || bpp < 1 || bpp > 8 ||
        (size_t)width > (SIZE_MAX - 7) / height / bpp / ((size_t)idx + 1)) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid bitmap dimensions"));
    }
    size_t bits = (size_t)width * height * bpp;
    if ((bits * (idx + 1u) + 7) / 8 > bufinfo.len) {
        mp_raise_ValueError(MP_ERROR_TEXT("short bitmap data"));
    }

    pixel_clip_t c;
    if (alpha && clip_pixels(&c, self->width, self->height, x, y, width, height)) {
        MARK_DIRTY(self, c.x, c.y, c.w, c.h);
        for (int row = 0; row < c.h; row++) {
            uint16_t *dst = self->frame_buffer + (c.y + row) * self->width + c.x;
            size_t bit = bits * idx + ((size_t)(c.sy + row) * width + c.sx) * bpp;
            for (int i = 0; i < c.w; i++, bit += bpp) {
                size_t index = packed_pixel(bufinfo.buf, bit, bpp);
                if (index >= palette_len) {
                    mp_raise_ValueError(MP_ERROR_TEXT("short bitmap palette"));
                }
                uint16_t color = mp_obj_get_int(palette[index]);
                dst[i] = alpha_blend_565(_swap_bytes(color), dst[i], alpha);
            }
        }
    }
    return mp_const_none;
}

static mp_obj_t s3lcd_bitmap(size_t n_args, const mp_obj_t *args) {

    if (mp_obj_is_type(args[1], &mp_type_tuple)) {
        return s3lcd_bitmap_from_tuple(n_args, args);
    } else {
        if (mp_obj_is_type(args[1], &mp_type_module)) {
            return s3lcd_bitmap_from_module(n_args, args);
        }
    }

    mp_raise_TypeError(MP_ERROR_TEXT("bitmap requires either module or tuple."));
    return mp_const_none;
}

static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_bitmap_obj, 4, 6, s3lcd_bitmap);

///
/// .text(font, text, x, y {, color, background, alpha})
/// Draw clipped fixed-width text. Alpha 0 preserves the original pixels.
/// required parameters:
/// -- font: a fixed-width bitmap font module
/// -- x: x position
/// -- y: y position
/// -- text: str, bytes or an integer character code
/// optional parameters:
/// -- color: text color
/// -- background: background color
/// -- alpha: alpha value (0-255)
///

static mp_obj_t s3lcd_text(size_t n_args, const mp_obj_t *args) {
    uint8_t single_char_s;
    const uint8_t *source = NULL;
    size_t source_len = 0;

    // extract arguments
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_obj_dict_t *dict = font_dict(args[1]);

    if (mp_obj_is_int(args[2])) {
        mp_int_t c = mp_obj_get_int(args[2]);
        single_char_s = (c & 0xff);
        source = &single_char_s;
        source_len = 1;
    } else if (mp_obj_is_str(args[2])) {
        source = (uint8_t *) mp_obj_str_get_str(args[2]);
        source_len = strlen((char *)source);
    } else if (mp_obj_is_type(args[2], &mp_type_bytes)) {
        mp_obj_t text_data_buff = args[2];
        mp_buffer_info_t text_bufinfo;
        mp_get_buffer_raise(text_data_buff, &text_bufinfo, MP_BUFFER_READ);
        source = text_bufinfo.buf;
        source_len = text_bufinfo.len;
    } else {
        mp_raise_TypeError(MP_ERROR_TEXT("text requires either int, str or bytes."));
        return mp_const_none;
    }

    mp_int_t x0 = mp_obj_get_int(args[3]);
    mp_int_t y0 = mp_obj_get_int(args[4]);

    const mp_int_t width = mp_obj_get_int(mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_WIDTH)));
    const mp_int_t height = mp_obj_get_int(mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_HEIGHT)));
    const uint8_t first = mp_obj_get_int(mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_FIRST)));
    const uint8_t last = mp_obj_get_int(mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_LAST)));

    mp_obj_t font_data_buff = mp_obj_dict_get(dict, MP_OBJ_NEW_QSTR(MP_QSTR_FONT));
    mp_buffer_info_t bufinfo;
    mp_get_buffer_raise(font_data_buff, &bufinfo, MP_BUFFER_READ);
    const uint8_t *font_data = bufinfo.buf;

    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, fg_color, WHITE)
    OPTIONAL_ARG(6, mp_int_t, mp_obj_get_int, bg_color, BLACK)
    OPTIONAL_ARG(7, mp_int_t, mp_obj_get_int, alpha, 255)

    if (width <= 0 || width > UINT16_MAX || width % 8 || height <= 0 || height > UINT16_MAX) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid fixed font dimensions"));
    }
    size_t glyph_bytes = (size_t)(width / 8) * height;
    while (source_len-- && x0 < self->width) {
        uint8_t chr = *source++;
        if (chr >= first && chr <= last) {
            size_t index = chr - first;
            if (index >= bufinfo.len / glyph_bytes) {
                mp_raise_ValueError(MP_ERROR_TEXT("short glyph data"));
            }
            draw_glyph(self, x0, y0, width, height, font_data + index * glyph_bytes, 0,
                1, fg_color, bg_color, alpha);
            x0 += width;
        }
    }
    return mp_const_none;
}

static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_text_obj, 5, 8, s3lcd_text);

// Rotation selects a new logical orientation. Redraw after changing it.
static mp_obj_t s3lcd_rotation(mp_obj_t obj, mp_obj_t value) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(obj);
    int r = mp_obj_get_int(value) & 3;
    if ((r ^ self->rotation) & 1) {
        if (self->win) {
            SDL_Texture *next = SDL_CreateTexture(self->renderer, SDL_PIXELFORMAT_RGB565,
                SDL_TEXTUREACCESS_STREAMING, self->height, self->width);
            if (!next) {
                mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("rotation: %s"), SDL_GetError());
            }
            SDL_DestroyTexture(self->texture);
            self->texture = next;
            SDL_SetWindowSize(self->win, self->height * self->x_scale, self->width * self->y_scale);
        }
        int w = self->width;
        self->width = self->height;
        self->height = w;
    }
    self->rotation = r;
    self->top = self->offset = 0;
    self->rows = self->height;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(s3lcd_rotation_obj, s3lcd_rotation);

///
/// #### .width()
/// Returns the width of the display in pixels.

static mp_obj_t s3lcd_width(mp_obj_t self_in) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(self_in);
    return mp_obj_new_int(self->width);
}
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_width_obj, s3lcd_width);

///
/// #### .height()
/// Returns the height of the display in pixels.

static mp_obj_t s3lcd_height(mp_obj_t self_in) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(self_in);
    return mp_obj_new_int(self->height);
}
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_height_obj, s3lcd_height);

///
/// #### .scroll(xstep, ystep{, fill=0})
/// Scroll the framebuffer in the given direction.
///
///     * **Required Parameters:**
///         * ``xstep``: Number of pixels to scroll in the x direction. Negative values scroll left, positive values scroll right.
///         * ``ystep``: Number of pixels to scroll in the y direction. Negative values scroll up, positive values scroll down.
///
///     * **Optional Parameters:**
///         * ``fill``: Fill color for the new pixels.
///
/// Based on the MicroPython framedbuffer scroll function.

static mp_obj_t s3lcd_scroll(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_int_t xstep = mp_obj_get_int(args[1]);
    mp_int_t ystep = mp_obj_get_int(args[2]);
    OPTIONAL_ARG(3, mp_int_t, mp_obj_get_int, fill, 0)

    if (scroll_pixels(self->frame_buffer, self->width, self->height, xstep, ystep, n_args > 3, fill)) {
        MARK_DIRTY(self, 0, 0, self->width, self->height);
    }
    return mp_const_none;
}

static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_scroll_obj, 3, 4, s3lcd_scroll);




/// #### .hline(x, y, w {, color, alpha})
/// Draw a horizontal line.
///
///     * **Required Parameters:**
///         * ``x``: x coordinate
///         * ``y``: y coordinate
///         * ``w``: width
///
///     * **Optional Parameters:**
///         * ``color``: color
///         * ``alpha``: alpha

static mp_obj_t s3lcd_hline(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_int_t x = mp_obj_get_int(args[1]);
    mp_int_t y = mp_obj_get_int(args[2]);
    mp_int_t w = mp_obj_get_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)

    fast_hline(self, x, y, w, color, alpha);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_hline_obj, 4, 6, s3lcd_hline);

///
/// .vline(x, y, height {, color, alpha})
/// Draw a vertical line.
/// required parameters:
/// -- x: x coordinate
/// -- y: y coordinate
/// -- height: number of pixels
/// optional parameters:
/// -- color: color
/// -- alpha: alpha
///

static mp_obj_t s3lcd_vline(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_int_t x = mp_obj_get_int(args[1]);
    mp_int_t y = mp_obj_get_int(args[2]);
    mp_int_t w = mp_obj_get_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)

    fast_vline(self, x, y, w, color, alpha);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_vline_obj, 4, 6, s3lcd_vline);

// Circle/Fill_Circle by https://github.com/c-logic
// https://github.com/russhughes/s3lcd_mpy/pull/46
// https://github.com/c-logic/s3lcd_mpy.git patch-1

///
/// .circle(xm, ym, r {, color, alpha})
/// Draw a circle.
/// required parameters:
/// -- xm: x coordinate
/// -- ym: y coordinate
/// -- r: radius
/// optional parameters:
/// -- color: color
/// -- alpha: alpha
///

static mp_obj_t s3lcd_circle(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_int_t xm = mp_obj_get_int(args[1]);
    mp_int_t ym = mp_obj_get_int(args[2]);
    mp_int_t r = mp_obj_get_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)

    mp_int_t f = 1 - r;
    mp_int_t ddF_x = 1;
    mp_int_t ddF_y = -2 * r;
    mp_int_t x = 0;
    mp_int_t y = r;

    draw_pixel(self, xm, ym + r, color, alpha);
    draw_pixel(self, xm, ym - r, color, alpha);
    draw_pixel(self, xm + r, ym, color, alpha);
    draw_pixel(self, xm - r, ym, color, alpha);
    while (x < y) {
        if (f >= 0) {
            y -= 1;
            ddF_y += 2;
            f += ddF_y;
        }
        x += 1;
        ddF_x += 2;
        f += ddF_x;
        draw_pixel(self, xm + x, ym + y, color, alpha);
        draw_pixel(self, xm - x, ym + y, color, alpha);
        draw_pixel(self, xm + x, ym - y, color, alpha);
        draw_pixel(self, xm - x, ym - y, color, alpha);
        draw_pixel(self, xm + y, ym + x, color, alpha);
        draw_pixel(self, xm - y, ym + x, color, alpha);
        draw_pixel(self, xm + y, ym - x, color, alpha);
        draw_pixel(self, xm - y, ym - x, color, alpha);
    }
    return mp_const_none;
}

static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_circle_obj, 4, 6, s3lcd_circle);

// Circle/Fill_Circle by https://github.com/c-logic
// https://github.com/russhughes/s3lcd_mpy/pull/46
// https://github.com/c-logic/s3lcd_mpy.git patch-1

///
/// .fill_circle(xm, ym, r {,color, alpha})
/// Draw a filled circle.
/// required parameters:
/// -- xm: x coordinate
/// -- ym: y coordinate
/// -- r: radius
/// optional parameters:
/// -- color: color
/// -- alpha: alpha
///

static mp_obj_t s3lcd_fill_circle(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_int_t xm = mp_obj_get_int(args[1]);
    mp_int_t ym = mp_obj_get_int(args[2]);
    mp_int_t r = mp_obj_get_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)

    mp_int_t f = 1 - r;
    mp_int_t ddF_x = 1;
    mp_int_t ddF_y = -2 * r;
    mp_int_t x = 0;
    mp_int_t y = r;

    fast_vline(self, xm, ym - y, 2 * y + 1, color, alpha);

    while (x < y) {
        if (f >= 0) {
            y -= 1;
            ddF_y += 2;
            f += ddF_y;
        }
        x += 1;
        ddF_x += 2;
        f += ddF_x;
        fast_vline(self, xm + x, ym - y, 2 * y + 1, color, alpha);
        fast_vline(self, xm + y, ym - x, 2 * x + 1, color, alpha);
        fast_vline(self, xm - x, ym - y, 2 * y + 1, color, alpha);
        fast_vline(self, xm - y, ym - x, 2 * x + 1, color, alpha);
    }
    return mp_const_none;
}

static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_fill_circle_obj, 4, 6, s3lcd_fill_circle);

///
/// .rect(x, y, w, h {, color, alpha})
/// Draw a rectangle.
/// required parameters:
/// -- x: x coordinate
/// -- y: y coordinate
/// -- w: width
/// -- h: height
/// optional parameters:
/// -- color: color
/// -- alpha: alpha
///

static mp_obj_t s3lcd_rect(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_int_t x = mp_obj_get_int(args[1]);
    mp_int_t y = mp_obj_get_int(args[2]);
    mp_int_t w = mp_obj_get_int(args[3]);
    mp_int_t h = mp_obj_get_int(args[4]);
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(6, mp_int_t, mp_obj_get_int, alpha, 255)

    fast_hline(self, x, y, w, color, alpha);
    fast_vline(self, x, y, h, color, alpha);
    fast_hline(self, x, y + h - 1, w, color, alpha);
    fast_vline(self, x + w - 1, y, h, color, alpha);
    return mp_const_none;
}

static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_rect_obj, 5, 7, s3lcd_rect);


/// #### .color565(r, g, b)
/// Convert RGB888 to RGB565.
///
///     * **Required Parameters:**
///         * ``r``: red
///         * ``g``: green
///         * ``b``: blue

static mp_obj_t s3lcd_color565(mp_obj_t r, mp_obj_t g, mp_obj_t b) {
    return MP_OBJ_NEW_SMALL_INT(color565(
        (uint8_t)mp_obj_get_int(r),
        (uint8_t)mp_obj_get_int(g),
        (uint8_t)mp_obj_get_int(b)));
}
static MP_DEFINE_CONST_FUN_OBJ_3(s3lcd_color565_obj, s3lcd_color565);

static void map_bitarray_to_rgb565(uint8_t const *bitarray, uint8_t *buffer, size_t length, int width,
    uint16_t color, uint16_t bg_color) {
    int row_pos = 0;
    for (size_t i = 0; i < length; i++) {
        uint8_t byte = bitarray[i];
        for (int bi = 7; bi >= 0; bi--) {
            uint8_t b = byte & (1 << bi);
            uint16_t cur_color = b ? color : bg_color;
            memcpy(buffer, &cur_color, sizeof(cur_color));
            buffer += sizeof(cur_color);
            row_pos++;
            if (row_pos >= width) {
                row_pos = 0;
                break;
            }
        }
    }
}

///
/// .map_bitarray_to_rgb565(bitarray, buffer, width {, color, bg_color})
/// Map byte-aligned rows to a writable RGB565 buffer. Width must be positive.
/// The module form takes the display as the first argument.
/// required parameters:
/// -- bitarray: bitarray
/// -- buffer: buffer
/// -- width: width
/// optional parameters:
/// -- color: color
/// -- bg_color: background color
///

static mp_obj_t s3lcd_map_bitarray_to_rgb565(size_t n_args, const mp_obj_t *args) {
    mp_buffer_info_t bitarray_info;
    mp_buffer_info_t buffer_info;

    mp_get_buffer_raise(args[1], &bitarray_info, MP_BUFFER_READ);
    mp_get_buffer_raise(args[2], &buffer_info, MP_BUFFER_WRITE);
    mp_int_t width = mp_obj_get_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, bg_color, BLACK)

    if (!bitarray_fits(bitarray_info.len, width, buffer_info.len)) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid width or short RGB565 output buffer"));
    }
    map_bitarray_to_rgb565(bitarray_info.buf, buffer_info.buf, bitarray_info.len, width, color, bg_color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_map_bitarray_to_rgb565_obj, 4, 7, s3lcd_map_bitarray_to_rgb565);

//
// jpg routines
//

// Per-call state. The NLR callback receives the address of the first member.
typedef struct {
    nlr_jump_callback_node_t cleanup;
    void *pool;
    mp_file_t *fp;                      // File pointer for input function
    uint8_t *fbuf;                      // Pointer to the frame buffer for output function
    uint16_t wfbuf;                     // Width of the frame buffer [pix]
    uint16_t left;                      // jpg crop left column
    uint16_t top;                       // jpg crop top row
    uint16_t right;                     // jpg crop right column
    uint16_t bottom;                    // jpg crop bottom row

    s3lcd_obj_t *self;                  // display object

    uint8_t *data;                      // Pointer to the input data
    uint32_t dataIdx;                   // Index of the input data
    uint32_t dataLen;                   // Length of the input data

} IODEV;

//
// buffer input function
//

static unsigned int buffer_in_func(     // Returns number of bytes read (zero on error)
    JDEC *jd,                           // Decompression object
    uint8_t *buff,                      // Pointer to the read buffer (null to remove data)
    unsigned int nbyte) {               // Number of bytes to read/remove
    IODEV *dev = (IODEV *)jd->device;

    if (dev->dataIdx + nbyte > dev->dataLen) {
        nbyte = dev->dataLen - dev->dataIdx;
    }

    if (buff && nbyte) {
        memcpy(buff, (uint8_t *)(dev->data + dev->dataIdx), nbyte);
    }

    dev->dataIdx += nbyte;
    return nbyte;
}


//
// file input function
//

static unsigned int file_in_func(           // Returns number of bytes read (zero on error)
    JDEC *jd,                               // Decompression object
    uint8_t *buff,                          // Pointer to the read buffer (null to remove data)
    unsigned int nbyte) {                   // Number of bytes to read/remove
    IODEV *dev = (IODEV *)jd->device;       // Device identifier for the session (5th argument of jd_prepare function)
    unsigned int nread;

    if (buff) {                             // Read data from input stream
        nread = (unsigned int)mp_readinto(dev->fp, buff, nbyte);
        return nread;
    }

    // Remove data from input stream if buff was NULL
    mp_seek(dev->fp, nbyte, SEEK_CUR);
    return 0;
}

//
// jpg output function
//

static int jpg_out(                                         // 1:Ok, 0:Aborted
    JDEC *jd,                                               // Decompression object
    void *bitmap,                                           // Bitmap data to be output
    JRECT *rect) {                                          // Rectangular region of output image
    IODEV *dev = (IODEV *)jd->device;
    uint16_t wd = dev->wfbuf;
    uint16_t ws = rect->right - rect->left + 1;
    uint16_t stride = wd - ws;

    // Copy the decompressed RGB rectangular to the frame buffer (assuming RGB565)
    uint16_t *src = (uint16_t *) bitmap;
    uint16_t *dst = (uint16_t *) dev->fbuf + ((rect->top + jd->y_offs) * dev->wfbuf + rect->left + jd->x_offs);

    for (int y = rect->top; y <= rect->bottom; y++) {
        for (int x = rect->left; x <= rect->right; x++) {
            if ( x+jd->x_offs < 0 || x+jd->x_offs >= dev->self->width || y+jd->y_offs < 0 || y+jd->y_offs >= dev->self->height) {
                src++;
                dst++;
            }
            else {
                *dst++ = *src++;
            }
        }
        dst += stride;
    }
    return 1;
}

//
// output function for jpg_decode
//

static int out_crop(                                // 1:Ok, 0:Aborted
    JDEC *jd,                                       // Decompression object
    void *bitmap,                                   // Bitmap data to be output
    JRECT *rect) {                                  // Rectangular region of output image
    IODEV *dev = (IODEV *)jd->device;

    if (dev->left <= rect->right &&
        dev->right >= rect->left &&
        dev->top <= rect->bottom &&
        dev->bottom >= rect->top) {
        uint16_t left = MAX(dev->left, rect->left);
        uint16_t top = MAX(dev->top, rect->top);
        uint16_t right = MIN(dev->right, rect->right);
        uint16_t bottom = MIN(dev->bottom, rect->bottom);
        uint16_t dev_width = dev->right - dev->left + 1;
        uint16_t rect_width = rect->right - rect->left + 1;
        uint16_t width = (right - left + 1) * 2;
        uint16_t row;

        for (row = top; row <= bottom; row++) {
            memcpy(
                (uint16_t *)dev->fbuf + ((row - dev->top) * dev_width) + left - dev->left,
                (uint16_t *)bitmap + ((row - rect->top) * rect_width) + left - rect->left,
                width);
        }
    }
    return 1;   // Continue to decompress
}

static const char *jpeg_result_description(JRESULT result) {
    switch (result) {
        case JDR_INTR:
            return "Interrupted by the output callback (JDR_INTR)";
        case JDR_INP:
            return "Could not read the JPEG or the input ended early (JDR_INP)";
        case JDR_MEM1:
            return "JPEG decoder work pool too small (JDR_MEM1)";
        case JDR_MEM2:
            return "JPEG segment exceeds the decoder input buffer (JDR_MEM2)";
        case JDR_PAR:
            return "Invalid JPEG decoder parameter (JDR_PAR)";
        case JDR_FMT1:
            return "Invalid or damaged JPEG data (JDR_FMT1)";
        case JDR_FMT2:
            return "Unsupported JPEG feature (JDR_FMT2)";
        case JDR_FMT3:
            return "Unsupported JPEG format (JDR_FMT3)";
        default:
            return "Unknown JPEG decoder result";
    }
}

static bool jpeg_detailed_errors(mp_map_t *kw_args) {
    static const mp_arg_t allowed_args[] = {
        {MP_QSTR_detailed_errors, MP_ARG_BOOL | MP_ARG_KW_ONLY, {.u_bool = true}},
    };
    mp_arg_val_t parsed;
    mp_arg_parse_all(0, NULL, kw_args, MP_ARRAY_SIZE(allowed_args), allowed_args, &parsed);
    return parsed.u_bool;
}

static MP_NORETURN void raise_jpeg_error(bool detailed, bool preparing, JRESULT result) {
    const char *stage = preparing ? "prepare" : "decompress";
    if (detailed) {
        mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("jpg %s failed. %s, code %d."),
            stage, jpeg_result_description(result), (int)result);
    }
    mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("jpg %s failed: %d."), stage, (int)result);
}

// Also runs when a MicroPython file operation or allocation raises.
enum { JPEG_POOL_SIZE = 3100 };
static void jpeg_cleanup(void *context) {
    IODEV *dev = context;
    if (dev->pool) {
        m_del(uint8_t, dev->pool, JPEG_POOL_SIZE);
    }
    if (!dev->self && dev->fbuf) {
        // Only jpg_decode allocates an output buffer. The display owns its framebuffer.
        m_del(uint8_t, dev->fbuf, 2 * (size_t)(dev->right - dev->left + 1) * (dev->bottom - dev->top + 1));
    }
    if (dev->fp) {
        mp_close(dev->fp);
    }
}

// A NULL display requests a new RGB565 bytearray instead of direct drawing.
static mp_obj_t jpeg_process(s3lcd_obj_t *display, mp_obj_t source, mp_int_t x, mp_int_t y,
    mp_int_t width, mp_int_t height, bool detailed) {
    IODEV dev = {.self = display};
    JDEC decoder = {0};
    const size_t pool_size = JPEG_POOL_SIZE;
    nlr_push_jump_callback(&dev.cleanup, jpeg_cleanup);
    dev.pool = m_malloc(pool_size);
    if (mp_obj_is_type(source, &mp_type_bytes)) {
        mp_buffer_info_t buf;
        mp_get_buffer_raise(source, &buf, MP_BUFFER_READ);
        dev.data = buf.buf;
        dev.dataLen = buf.len;
    } else {
        dev.fp = mp_open(mp_obj_str_get_str(source), "rb");
    }

    JRESULT result = jd_prepare(&decoder, dev.fp ? file_in_func : buffer_in_func,
        dev.pool, pool_size, &dev);
    if (result != JDR_OK) {
        nlr_pop_jump_callback(true);
        raise_jpeg_error(detailed, true, result);
    }

    size_t size = 0;
    if (display) {
        decoder.x_offs = x;
        decoder.y_offs = y;
        dev.fbuf = (uint8_t *)display->frame_buffer;
        dev.wfbuf = display->width;
        MARK_DIRTY(display, x, y, decoder.width, decoder.height);
    } else {
        if (width == -1) {
            width = decoder.width;
        }
        if (height == -1) {
            height = decoder.height;
        }
        // Crop coordinates are 16-bit, and the allocation must not wrap.
        if (width <= 0 || height <= 0 || x < 0 || y < 0 ||
            width > UINT16_MAX - x || height > UINT16_MAX - y ||
            (size_t)width > SIZE_MAX / 2 / height) {
            mp_raise_ValueError(MP_ERROR_TEXT("invalid JPEG crop"));
        }
        dev.left = x;
        dev.top = y;
        dev.right = x + width - 1;
        dev.bottom = y + height - 1;
        size = 2 * (size_t)width * height;
        dev.fbuf = m_malloc0(size);
    }

    result = jd_decomp(&decoder, display ? jpg_out : out_crop, 0);
    if (result != JDR_OK) {
        nlr_pop_jump_callback(true);
        raise_jpeg_error(detailed, false, result);
    }

    mp_obj_t output = mp_const_none;
    if (!display) {
        mp_obj_t items[] = {
            mp_obj_new_bytearray_by_ref(size, dev.fbuf), mp_obj_new_int(width), mp_obj_new_int(height)
        };
        output = mp_obj_new_tuple(3, items);
        dev.fbuf = NULL;  // The returned bytearray now owns the GC allocation.
    }
    nlr_pop_jump_callback(true);
    return output;
}

///
/// .jpg(filename, x, y, *, detailed_errors=True)
/// Draw JPEG data at x, y.
/// required parameters:
/// -- filename: str path or encoded JPEG bytes
/// -- x: x
/// -- y: y
/// optional parameters:
/// -- detailed_errors: keyword-only. Pass False for legacy numeric RuntimeError messages.

static mp_obj_t s3lcd_jpg(size_t n_args, const mp_obj_t *args, mp_map_t *kw_args) {
    // Preserve the previously accepted (ignored) fourth positional argument.
    mp_arg_check_num(n_args, kw_args->used, 4, 5, true);
    s3lcd_obj_t *self = drawing_display(args[0]);
    return jpeg_process(self, args[1], mp_obj_get_int(args[2]), mp_obj_get_int(args[3]),
        0, 0, jpeg_detailed_errors(kw_args));
}
static MP_DEFINE_CONST_FUN_OBJ_KW(s3lcd_jpg_obj, 4, s3lcd_jpg);

///
/// .jpg_decode(filename, *, detailed_errors=True)
/// Decode the entire JPEG and return (RGB565 bytearray, width, height).
/// required parameters:
/// -- filename: str path or encoded JPEG bytes
/// optional parameters:
/// -- detailed_errors: keyword-only. Pass False for legacy numeric RuntimeError messages.
///
/// .jpg_decode(filename, x, y, width, height, *, detailed_errors=True)
/// Decode a source rectangle and return (RGB565 bytearray, width, height).
/// required parameters:
/// -- filename: str path or encoded JPEG bytes
/// -- x, y: top-left pixel of the source rectangle
/// -- width, height: dimensions of the source rectangle in pixels
/// optional parameters:
/// -- detailed_errors: keyword-only. Pass False for legacy numeric RuntimeError messages.
///

static mp_obj_t s3lcd_jpg_decode(size_t n_args, const mp_obj_t *args, mp_map_t *kw_args) {
    if (n_args != 2 && n_args != 6) {
        mp_raise_TypeError(MP_ERROR_TEXT("jpg_decode requires either 1 or 5 arguments"));
    }
    bool detailed = jpeg_detailed_errors(kw_args);
    if (n_args == 2) {
        return jpeg_process(NULL, args[1], 0, 0, -1, -1, detailed);
    }
    return jpeg_process(NULL, args[1], mp_obj_get_int(args[2]), mp_obj_get_int(args[3]),
        mp_obj_get_int(args[4]), mp_obj_get_int(args[5]), detailed);
}
static MP_DEFINE_CONST_FUN_OBJ_KW(s3lcd_jpg_decode_obj, 2, s3lcd_jpg_decode);


//
// PNG Routines using the pngle library from https://github.com/kikuchan/pngle
// licensed under the MIT License
//

typedef struct _PNG_USER_DATA {
    s3lcd_obj_t *self;
    int32_t top;                                    // draw png starting at this row
    int32_t left;                                   // draw png starting at this column
    int16_t fg_color;                               // override foreground color
} PNG_USER_DATA;

void pngle_on_draw(pngle_t *pngle, uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint8_t rgba[4]) {
    PNG_USER_DATA *user_data = pngle_get_user_data(pngle);
    s3lcd_obj_t *self = user_data->self;

    int64_t left = (int64_t)x + user_data->left;
    int64_t top = (int64_t)y + user_data->top;
    int64_t right = MIN(left + w, self->width);
    int64_t bottom = MIN(top + h, self->height);
    left = MAX(0, left);
    top = MAX(0, top);
    if (left < right && top < bottom) {
        _fill_rect(self, left, top, right - left, bottom - top,
            color565(rgba[0], rgba[1], rgba[2]), rgba[3]);
    }
}

/// #### .png(filename, x, y)
/// Draw a PNG image on the display
///
///     * **Required Parameters:**
///         * ``filename``: the name of the file to load
///         * ``x``: the x coordinate to draw the image
///         * ``y``: the y coordinate to draw the image

#define PNG_BUFFER_SIZE 32768

static mp_obj_t s3lcd_png(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);

    mp_int_t x = mp_obj_get_int(args[2]);
    mp_int_t y = mp_obj_get_int(args[3]);

    char buf[PNG_BUFFER_SIZE];
    int len, remain = 0;

    PNG_USER_DATA user_data = {
        self, y, x, WHITE
    };

    // allocate new pngle_t and store in self to protect memory from gc
    self->work = pngle_new(self);
    pngle_t *pngle = (pngle_t *)self->work;
    pngle_set_user_data(pngle, (void *)&user_data);
    pngle_set_draw_callback(pngle, pngle_on_draw);

    if (mp_obj_is_type(args[1], &mp_type_bytes)) {
        mp_buffer_info_t bufinfo;
        mp_get_buffer_raise(args[1], &bufinfo, MP_BUFFER_READ);
        int fed = pngle_feed(pngle, bufinfo.buf, bufinfo.len);
        if (fed < 0) {
            mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("png decompress failed: %s"), pngle_error(pngle));
        }
    } else {
        const char *filename = mp_obj_str_get_str(args[1]);
        FILE *fp = fopen(filename, "rb");
        if (!fp) {
            mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("cannot open file: %s"), filename);
        }
        while ((len = (int)fread(buf + remain, 1, PNG_BUFFER_SIZE - remain, fp)) > 0) {
            int fed = pngle_feed(pngle, buf, remain + len);
            if (fed < 0) {
                fclose(fp);
                mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("png decompress failed: %s"), pngle_error(pngle));
            }
            remain = remain + len - fed;
            if (remain > 0) {
                memmove(buf, buf + fed, remain);
            }
        }
        fclose(fp);
    }
    pngle_destroy(pngle);
    self->work = NULL;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_png_obj, 4, 4, s3lcd_png);

//
//  png_write fileio callback functions
//

int32_t pngWrite(PNGFILE *pFile, uint8_t *pBuf, int32_t iLen) {
    return mp_write((mp_file_t *)pFile->fHandle, pBuf, iLen);
}

int32_t pngRead(PNGFILE *pFile, uint8_t *pBuf, int32_t iLen) {
    return mp_readinto((mp_file_t *)pFile->fHandle, pBuf, iLen);
}

int32_t pngSeek(PNGFILE *pFile, int32_t iPosition) {
    return mp_seek((mp_file_t *)pFile->fHandle, iPosition, SEEK_SET);
}

void *pngOpen(const char *szFilename) {
    return (void *)mp_open(szFilename, "w+b");
}

void pngClose(PNGFILE *pFile) {
    mp_close((mp_file_t *)pFile->fHandle);
}

/// #### .png_write(file_name{ x, y, width, height})
/// save the framebuffer to a png file using PNGenc from
/// https://github.com/bitbank2/PNGenc
///
///     * **Required Parameters:**
///         * ``filename``: the name of the file to save
///
///     * **Optional Parameters:**
///         * ``x``: the x coordinate to start saving
///         * ``y``: the y coordinate to start saving
///         * ``width``: the width of the area to save
///         * ``height``: the height of the area to save
///
///     * **Returns:**
///         * ``file``: size in bytes of the saved file

static mp_obj_t s3lcd_png_write(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    const char *filename = mp_obj_str_get_str(args[1]);
    int data_size = 0;
    int work_buffer_size = self->width * 3 * 2;
    int rc;

    if (n_args == 2 || n_args == 6) {
        OPTIONAL_ARG(2, mp_int_t, mp_obj_get_int, x, 0)
        OPTIONAL_ARG(3, mp_int_t, mp_obj_get_int, y, 0)
        OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, width, self->width)
        OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, height, self->height)

        if (width > 0 && height > 0 && x >= 0 && y >= 0 &&
            width <= self->width - x && height <= self->height - y) {

            PNGIMAGE *pPNG = (PNGIMAGE *) m_malloc(sizeof(PNGIMAGE));
            if (pPNG == NULL) {
                mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("memory allocation failed"));
            }
            self->work = pPNG;

            self->work_buffer = (uint16_t *) m_malloc(work_buffer_size);
            if (self->work_buffer == NULL) {
                mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("memory allocation failed"));
            }

            rc = PNG_openFile(pPNG, filename, pngOpen, pngClose, pngRead, pngWrite, pngSeek);
            if (rc != PNG_SUCCESS) {
                mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Error opening output file"));
            }

            rc = PNG_encodeBegin(pPNG, width, height, PNG_PIXEL_TRUECOLOR, 24, NULL, 9);
            if (rc == PNG_SUCCESS) {
                for (int row = 0; row < height && rc == PNG_SUCCESS; row++) {
                    uint16_t *p = self->frame_buffer + (y + row) * self->width + x;
                    rc = PNG_addRGB565Line(pPNG, p, self->work_buffer, row);
                }
                data_size = PNG_close(pPNG);
            }
            m_del_obj(PNGIMAGE, pPNG);
            self->work = NULL;
            m_del(uint8_t, self->work_buffer, work_buffer_size);
            self->work_buffer = NULL;
        }
    } else {
        mp_raise_TypeError(MP_ERROR_TEXT("png_write requires either 1 or 5 arguments"));
    }

    return mp_obj_new_int(data_size);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_png_write_obj, 2, 6, s3lcd_png_write);


//
// Draw the polygon at the given x, y location rotated around cx, cy, angle degrees in the given color
//

static void draw_polygon_outline(s3lcd_obj_t *self, uint16_t x, uint16_t y, Polygon *polygon, uint16_t color) {

    for (int idx = 1; idx < polygon->length; idx++) {
        line(
            self,
            x + (int)(polygon->points[idx - 1].x + MICROPY_FLOAT_CONST(0.5)),
            y + (int)(polygon->points[idx - 1].y + MICROPY_FLOAT_CONST(0.5)),
            x + (int)(polygon->points[idx].x + MICROPY_FLOAT_CONST(0.5)),
            y + (int)(polygon->points[idx].y + MICROPY_FLOAT_CONST(0.5)),
            color,
            255);
    }
}

/// #### .polygon_center(polygon)
/// Return the center of a polygon as an (x, y) tuple
///
///     * **Required Parameters:**
///         * ``polygon``: a list of (x, y) tuples

static mp_obj_t s3lcd_polygon_center(size_t n_args, const mp_obj_t *args) {
    size_t poly_len;
    mp_obj_t *polygon;
    mp_obj_get_array(args[1], &poly_len, &polygon);

    mp_float_t sum = 0.0;
    int vsx = 0;
    int vsy = 0;

    if (poly_len > 0) {
        for (size_t idx = 0; idx < poly_len; idx++) {
            size_t point_from_poly_len;
            mp_obj_t *point_from_poly;
            mp_obj_get_array(polygon[idx], &point_from_poly_len, &point_from_poly);
            if (point_from_poly_len < 2) {
                mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
            }

            mp_int_t v1x = mp_obj_get_int(point_from_poly[0]);
            mp_int_t v1y = mp_obj_get_int(point_from_poly[1]);

            mp_obj_get_array(polygon[(idx + 1) % poly_len], &point_from_poly_len, &point_from_poly);
            if (point_from_poly_len < 2) {
                mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
            }

            mp_int_t v2x = mp_obj_get_int(point_from_poly[0]);
            mp_int_t v2y = mp_obj_get_int(point_from_poly[1]);

            mp_float_t cross = v1x * v2y - v1y * v2x;
            sum += cross;
            vsx += (int)((v1x + v2x) * cross);
            vsy += (int)((v1y + v2y) * cross);
        }

        mp_float_t z = 1.0 / (3.0 * sum);
        vsx = (int)(vsx * z);
        vsy = (int)(vsy * z);
    } else {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
    }

    mp_obj_t center[2] = {mp_obj_new_int(vsx), mp_obj_new_int(vsy)};
    return mp_obj_new_tuple(2, center);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_polygon_center_obj, 2, 2, s3lcd_polygon_center);

//
// RotatePolygon: Rotate a polygon around a center point angle radians
//

static void RotatePolygon(Polygon *polygon, Point center, mp_float_t angle) {
    if (polygon->length == 0) {
        return;                                     /* reject null polygons */

    }
    mp_float_t cosAngle = MICROPY_FLOAT_C_FUN(cos)(angle);
    mp_float_t sinAngle = MICROPY_FLOAT_C_FUN(sin)(angle);

    for (int i = 0; i < polygon->length; i++) {
        mp_float_t dx = (polygon->points[i].x - center.x);
        mp_float_t dy = (polygon->points[i].y - center.y);

        polygon->points[i].x = center.x + (int)0.5 + (dx * cosAngle - dy * sinAngle);
        polygon->points[i].y = center.y + (int)0.5 + (dx * sinAngle + dy * cosAngle);
    }
}

//
// public-domain code by Darel Rex Finley, 2007
// https://alienryderflex.com/polygon_fill/
//

#define MAX_POLY_CORNERS 32
static void PolygonFill(s3lcd_obj_t *self, Polygon *polygon, Point location, uint16_t color, uint8_t alpha) {
    int nodes, nodeX[MAX_POLY_CORNERS], pixelY, i, j, swap;

    int minX = INT_MAX;
    int maxX = INT_MIN;
    int minY = INT_MAX;
    int maxY = INT_MIN;

    for (i = 0; i < polygon->length; i++) {
        if (polygon->points[i].x < minX) {
            minX = (int)polygon->points[i].x;
        }

        if (polygon->points[i].x > maxX) {
            maxX = (int)polygon->points[i].x;
        }

        if (polygon->points[i].y < minY) {
            minY = (int)polygon->points[i].y;
        }

        if (polygon->points[i].y > maxY) {
            maxY = (int)polygon->points[i].y;
        }
    }

    // Loop through the rows
    for (pixelY = minY; pixelY < maxY; pixelY++) {
        // Build a list of nodes.
        nodes = 0;
        j = polygon->length - 1;
        for (i = 0; i < polygon->length; i++) {
            if ((polygon->points[i].y < pixelY && polygon->points[j].y >= pixelY) ||
                (polygon->points[j].y < pixelY && polygon->points[i].y >= pixelY)) {
                if (nodes < MAX_POLY_CORNERS) {
                    nodeX[nodes++] = (int)(polygon->points[i].x +
                        (pixelY - polygon->points[i].y) /
                        (polygon->points[j].y - polygon->points[i].y) *
                        (polygon->points[j].x - polygon->points[i].x));
                } else {
                    mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon too complex increase MAX_POLY_CORNERS."));
                }
            }
            j = i;
        }

        // Sort the nodes, via a simple “Bubble” sort.
        i = 0;
        while (i < nodes - 1) {
            if (nodeX[i] > nodeX[i + 1]) {
                swap = nodeX[i];
                nodeX[i] = nodeX[i + 1];
                nodeX[i + 1] = swap;
                if (i) {
                    i--;
                }
            } else {
                i++;
            }
        }

        // Fill the pixels between node pairs.
        for (i = 0; i < nodes; i += 2) {
            if (nodeX[i] >= maxX) {
                break;
            }

            if (nodeX[i + 1] > minX) {
                if (nodeX[i] < minX) {
                    nodeX[i] = minX;
                }

                if (nodeX[i + 1] > maxX) {
                    nodeX[i + 1] = maxX;
                }

                fast_hline(self, (int)location.x + nodeX[i], (int)location.y + pixelY, nodeX[i + 1] - nodeX[i] + 1, color, alpha);
            }
        }
    }
}

///
/// .polygon(polygon, x, y {, color, alpha, angle, cx, cy})
/// Draw a polygon.
/// required parameters:
/// -- polygon: a list of points [(x1, y1), (x2, y2), ...]
/// -- x: x coordinate
/// -- y: y coordinate
/// optional parameters:
/// -- color: color
/// -- alpha: alpha
/// -- angle: signed angle in radians
/// -- cx: x coordinate of the center of rotation
/// -- cy: y coordinate of the center of rotation
///

static mp_obj_t s3lcd_polygon(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);

    size_t poly_len;
    mp_obj_t *polygon;
    mp_obj_get_array(args[1], &poly_len, &polygon);

    self->work = NULL;

    if (poly_len > 0) {
        mp_int_t x = mp_obj_get_int(args[2]);
        mp_int_t y = mp_obj_get_int(args[3]);
        OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
        OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)

        mp_float_t angle = 0.0;
        if (n_args > 6) {
            if (mp_obj_is_float(args[6])) {
                angle = mp_obj_float_get(args[6]);
            }
            if (mp_obj_is_int(args[6])) {
                angle = (mp_float_t)mp_obj_get_int(args[6]);
            }
        }

        OPTIONAL_ARG(7, mp_int_t, mp_obj_get_int, cx, 0)
        OPTIONAL_ARG(8, mp_int_t, mp_obj_get_int, cy, 0)

        self->work = m_malloc(poly_len * sizeof(Point));
        if (self->work) {
            Point *point = (Point *)self->work;

            for (size_t idx = 0; idx < poly_len; idx++) {
                size_t point_from_poly_len;
                mp_obj_t *point_from_poly;
                mp_obj_get_array(polygon[idx], &point_from_poly_len, &point_from_poly);
                if (point_from_poly_len < 2) {
                    mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
                }

                mp_int_t px = mp_obj_get_int(point_from_poly[0]);
                mp_int_t py = mp_obj_get_int(point_from_poly[1]);
                point[idx].x = px;
                point[idx].y = py;
            }

            Point center;
            center.x = cx;
            center.y = cy;

            Polygon polygon;
            polygon.length = poly_len;
            polygon.points = self->work;

            if (angle != 0) {
                RotatePolygon(&polygon, center, angle);
            }

            for (size_t idx = 1; idx < poly_len; idx++) {
                line(
                    self,
                    (int)point[idx - 1].x + x,
                    (int)point[idx - 1].y + y,
                    (int)point[idx].x + x,
                    (int)point[idx].y + y,
                    color,
                    alpha);
            }

            m_del(Point, self->work, poly_len);
            self->work = NULL;
        } else {
            mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
        }
    } else {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_polygon_obj, 4, 9, s3lcd_polygon);

//
//  filled convex polygon
//

///
/// .fill_polygon(polygon, x, y {, color, alpha, angle, cx, cy})
/// Draw a filled polygon.
/// required parameters:
/// -- polygon: a list of points [(x1, y1), (x2, y2), ...]
/// -- x: x coordinate
/// -- y: y coordinate
/// optional parameters:
/// -- color: color
/// -- alpha: alpha
/// -- angle: signed angle in radians
/// -- cx: x coordinate of the center of rotation
/// -- cy: y coordinate of the center of rotation
///

static mp_obj_t s3lcd_fill_polygon(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = drawing_display(args[0]);

    size_t poly_len;
    mp_obj_t *polygon;
    mp_obj_get_array(args[1], &poly_len, &polygon);

    self->work = NULL;

    if (poly_len > 0) {
        mp_int_t x = mp_obj_get_int(args[2]);
        mp_int_t y = mp_obj_get_int(args[3]);
        OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
        OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)

        mp_float_t angle = 0.0;
        if (n_args > 6) {
            if (mp_obj_is_float(args[6])) {
                angle = mp_obj_float_get(args[6]);
            }
            if (mp_obj_is_int(args[6])) {
                angle = (mp_float_t)mp_obj_get_int(args[6]);
            }
        }

        OPTIONAL_ARG(7, mp_int_t, mp_obj_get_int, cx, 0)
        OPTIONAL_ARG(8, mp_int_t, mp_obj_get_int, cy, 0)

        self->work = m_malloc(poly_len * sizeof(Point));
        if (self->work) {
            Point *point = (Point *)self->work;

            for (size_t idx = 0; idx < poly_len; idx++) {
                size_t point_from_poly_len;
                mp_obj_t *point_from_poly;
                mp_obj_get_array(polygon[idx], &point_from_poly_len, &point_from_poly);
                if (point_from_poly_len < 2) {
                    mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
                }

                point[idx].x = mp_obj_get_int(point_from_poly[0]);
                point[idx].y = mp_obj_get_int(point_from_poly[1]);
            }

            Point center = {cx, cy};
            Polygon polygon = {poly_len, self->work};

            if (angle != 0) {
                RotatePolygon(&polygon, center, angle);
            }

            Point location = {x, y};
            PolygonFill(self, &polygon, location, color, alpha);

            m_del(Point, self->work, poly_len);
            self->work = NULL;
        } else {
            mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
        }

    } else {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_fill_polygon_obj, 4, 9, s3lcd_fill_polygon);


void draw_arc(s3lcd_obj_t *self, uint16_t x, uint16_t y, int16_t start_angle_degrees, int16_t end_angle_degrees, uint16_t segments, uint16_t radius_x, uint16_t radius_y, uint16_t arc_width, uint16_t color) {

    if (start_angle_degrees == end_angle_degrees || arc_width == 0 || radius_x == 0 || radius_y == 0 || segments == 0) {
        return;
    }

    if (start_angle_degrees > end_angle_degrees) {
        int16_t temp = start_angle_degrees;

        start_angle_degrees = end_angle_degrees;
        end_angle_degrees = temp;
    }

    // Convert degrees to radians
    mp_float_t start_angle_radians = start_angle_degrees * RADIANS;
    mp_float_t end_angle_radians = end_angle_degrees * RADIANS;

    // Calculate start and end points
    int16_t x_start = x + (int)(radius_x * MICROPY_FLOAT_C_FUN(cos)(start_angle_radians) + MICROPY_FLOAT_CONST(0.5));
    int16_t y_start = y + (int)(radius_y * MICROPY_FLOAT_C_FUN(sin)(start_angle_radians) + MICROPY_FLOAT_CONST(0.5));
    int16_t x_end = x + (int)(radius_x * MICROPY_FLOAT_C_FUN(cos)(end_angle_radians) + MICROPY_FLOAT_CONST(0.5));
    int16_t y_end = y + (int)(radius_y * MICROPY_FLOAT_C_FUN(sin)(end_angle_radians) + MICROPY_FLOAT_CONST(0.5));

    // Calculate angle step
    mp_float_t angle_step = (end_angle_radians - start_angle_radians) / segments;

    // Bresenham's algorithm for drawing arcs
    for (mp_float_t angle = start_angle_radians; angle <= end_angle_radians; angle += angle_step) {
        int16_t x_current = x + (int)(radius_x * MICROPY_FLOAT_C_FUN(cos)(angle) + MICROPY_FLOAT_CONST(0.5));
        int16_t y_current = y + (int)(radius_y * MICROPY_FLOAT_C_FUN(sin)(angle) + MICROPY_FLOAT_CONST(0.5));

        // Draw a line segment from the previous point to the current point
        line(self, x_start, y_start, x_current, y_current, color, 255);

        // Update start point for the next iteration
        x_start = x_current;
        y_start = y_current;
    }

    // Draw a line segment from the previous point to the end point
    line(self, x_start, y_start, x_end, y_end, color, 255);
}

/// #### .draw_arc(`x`, `y`, `start_angle`, `end_angle`, `segments`, `rx`, `ry`, `w`, `color`)
/// Draw an arc.
///
///     * **Required Parameters:**
///         * ``x``: column to start at
///         * ``y``: row to start at
///         * ``start_angle``: start angle of the arc in degrees
///         * ``end_angle``: end angle of the arc in degrees
///         * ``segments``: number of segments to draw
///         * ``rx``: x radius of the arc
///         * ``ry``: y radius of the arc
///         * ``w``: width of the arc
///         * ``color``: color of the arc

static mp_obj_t s3lcd_arc(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    mp_int_t x = mp_obj_get_int(args[1]);
    mp_int_t y = mp_obj_get_int(args[2]);
    mp_int_t start_angle = mp_obj_get_int(args[3]);
    mp_int_t end_angle = mp_obj_get_int(args[4]);
    mp_int_t segments = mp_obj_get_int(args[5]);
    mp_int_t rx = mp_obj_get_int(args[6]);
    mp_int_t ry = mp_obj_get_int(args[7]);
    mp_int_t w = mp_obj_get_int(args[8]);
    mp_int_t color = mp_obj_get_int(args[9]);

    draw_arc(self, x, y, start_angle, end_angle, segments, rx, ry, w, color);
    return mp_const_none;
}

static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_arc_obj, 10, 10, s3lcd_arc);

void draw_filled_arc(s3lcd_obj_t *self, uint16_t x, uint16_t y, int16_t start_angle_degrees, int16_t end_angle_degrees, uint16_t segments, uint16_t radius_x, uint16_t radius_y, uint16_t color) {

    if (start_angle_degrees == end_angle_degrees || radius_x == 0 || radius_y == 0 || segments == 0) {
        return;
    }

    if (start_angle_degrees > end_angle_degrees) {
        int16_t temp = start_angle_degrees;

        start_angle_degrees = end_angle_degrees;
        end_angle_degrees = temp;
    }

    bool full_circle = (end_angle_degrees - start_angle_degrees) == 360;
    mp_float_t start_angle_radians = start_angle_degrees * RADIANS;
    mp_float_t end_angle_radians = end_angle_degrees * RADIANS;
    int points = 0;
    Point *arc_points = malloc(sizeof(Point) * (segments + 4));

    if (arc_points == NULL) {
        mp_raise_msg(&mp_type_OSError, MP_ERROR_TEXT("out of memory"));
    }

    if (!full_circle) {
        arc_points[points++] = (Point) {x, y};
    }

    mp_float_t angle_step = (end_angle_radians - start_angle_radians) / segments;
    uint16_t x_last = UINT16_MAX;
    uint16_t y_last = UINT16_MAX;

    for (mp_float_t angle = start_angle_radians; angle <= end_angle_radians; angle += angle_step) {
        uint16_t x_current = x + (int)(radius_x * MICROPY_FLOAT_C_FUN(cos)(angle) + MICROPY_FLOAT_CONST(0.5));
        uint16_t y_current = y + (int)(radius_y * MICROPY_FLOAT_C_FUN(sin)(angle) + MICROPY_FLOAT_CONST(0.5));

        if (x_current == x_last && y_current == y_last) {
            continue;
        }

        arc_points[points++] = (Point) {x_current, y_current};
        x_last = x_current;
        y_last = y_current;
    }

    uint16_t x_end = x + (int)(radius_x * MICROPY_FLOAT_C_FUN(cos)(end_angle_radians) + MICROPY_FLOAT_CONST(0.5));
    uint16_t y_end = y + (int)(radius_y * MICROPY_FLOAT_C_FUN(sin)(end_angle_radians) + MICROPY_FLOAT_CONST(0.5));

    arc_points[points++] = (Point) {x_end, y_end};

    if (!full_circle) {
        arc_points[points++] = (Point) {x, y};
    } else {
        arc_points[points++] = arc_points[0];
    }

    if (points > 2) {
        Polygon polygon = {points, arc_points};

        PolygonFill(self, &polygon, (Point) {0, 0}, color, 255);
        draw_polygon_outline(self, 0, 0, &polygon, color);
    }

    free(arc_points);
}

/// #### .fill_arc(`x`, `y`, `start_angle`, `end_angle`, `segments`, `rx`, `ry`, `color`)
/// Draw a filled arc.
///
///     * **Required Parameters:**
///         * ``x``: column to start at
///         * ``y``: row to start at
///         * ``start_angle``: start angle of the arc in degrees
///         * ``end_angle``: end angle of the arc in degrees
///         * ``segments``: number of segments to draw
///         * ``rx``: x radius of the arc
///         * ``ry``: y radius of the arc
///         * ``color``: color of the arc

static mp_obj_t s3lcd_fill_arc(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    mp_int_t x = mp_obj_get_int(args[1]);
    mp_int_t y = mp_obj_get_int(args[2]);
    mp_int_t start_angle = mp_obj_get_int(args[3]);
    mp_int_t end_angle = mp_obj_get_int(args[4]);
    mp_int_t segments = mp_obj_get_int(args[5]);
    mp_int_t rx = mp_obj_get_int(args[6]);
    mp_int_t ry = mp_obj_get_int(args[7]);
    mp_int_t color = mp_obj_get_int(args[8]);

    draw_filled_arc(self, x, y, start_angle, end_angle, segments, rx, ry, color);

    return mp_const_none;
}

static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_fill_arc_obj, 9, 9, s3lcd_fill_arc);

/// #### .show()
/// Show the buffer on the SDL2 window.
///
///     * **Optional Parameters:**
///         * ``frame_time``: minimum time between frames in ms.
///         * ``pathname``: path to save the frame as a .bmp file.
///
///     * **Returns:**
///         * ``delay_ms``: the time in ms to wait before the next frame or zero if no frame_time is set.
///
///     * **Raises:**
///         * ``ValueError``: if the buffer is the wrong size.
///         * ``RuntimeError``: for any SDL2 errors.

static void upload_rows(s3lcd_obj_t *self, int dst, int src, int rows) {
    SDL_Rect rect = {0, dst, self->width, rows};
    if (rows && SDL_UpdateTexture(self->texture, &rect, self->frame_buffer + src * self->width,
            self->width * 2) != 0) {
        mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("SDL upload: %s"), SDL_GetError());
    }
}

static void save_frame(s3lcd_obj_t *self, const char *path) {
    int w, h;
    if (!self->renderer || SDL_GetRendererOutputSize(self->renderer, &w, &h)) {
        mp_raise_ValueError(MP_ERROR_TEXT("no active renderer"));
    }
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("cannot allocate screenshot"));
    int failed = SDL_RenderReadPixels(self->renderer, NULL, SDL_PIXELFORMAT_ARGB8888,
        surface->pixels, surface->pitch) || SDL_SaveBMP(surface, path);
    SDL_FreeSurface(surface);
    if (failed) mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("screenshot: %s"), SDL_GetError());
}

static mp_obj_t s3lcd_show(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);

    if (!self->win) mp_raise_ValueError(MP_ERROR_TEXT("call init() first"));
    // if show() is called before poll_event() is ever called,
    //  check for SDL_QUIT event and raise SystemExit if found

    if (self->auto_poll_events) {
        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_MOUSEMOTION:
                    s3lcd_mouse_buttons = SDL_GetMouseState(&s3lcd_mouse_x, &s3lcd_mouse_y);
                    break;

                case SDL_QUIT:
                    mp_raise_msg(&mp_type_SystemExit, MP_ERROR_TEXT("Window closed"));
                    break;

                default:
                    break;
            }
        }
    }


    OPTIONAL_ARG(1, uint64_t, mp_obj_get_int, frame_time, 0)
    OPTIONAL_ARG(2, const char *, mp_obj_str_get_str, path_name, NULL)

    char file_name[PATH_MAX];
    uint32_t delay_ms = 0;

    if (self->offset) {
        int top = self->top, end = top + self->rows, offset = self->offset;
        upload_rows(self, 0, 0, top);
        upload_rows(self, top, top + offset, self->rows - offset);
        upload_rows(self, end - offset, top, offset);
        upload_rows(self, end, end, self->height - end);
    } else {
        upload_rows(self, 0, 0, self->height);
    }

    // Render (NULL src/dst copies the whole texture to the render target)
    if (SDL_RenderCopy(self->renderer, self->texture, NULL, NULL) != 0) {
        mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("SDL_RenderCopy error: %s"), SDL_GetError());
    }


    // If a frame_time is set, calculate the number of ms to wait before the next frame.
    if (frame_time) {
        uint64_t current_ticks = SDL_GetTicks();
        uint64_t elapsed_ms = current_ticks - self->last_show_ms;
        delay_ms = (frame_time > elapsed_ms) ? frame_time - elapsed_ms : 0;
        self->last_show_ms = current_ticks;
    }

    // If a path_name is set, save the frame as a numbered .bmp file.
    if (path_name && *path_name) {
        int length = snprintf(file_name, sizeof(file_name), "%s_%u.bmp", path_name, (unsigned)self->screen_shot_counter);
        if (length < 0 || (size_t)length >= sizeof(file_name)) {
            mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("error creating file name for screenshot"));
        }

        save_frame(self, file_name);
        self->screen_shot_counter++;
    }

    SDL_RenderPresent(self->renderer);
    // Return the delay in ms or zero if no frame_time is set.
    return mp_obj_new_int(delay_ms);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_show_obj, 1, 3, s3lcd_show);

/// #### .event()
/// Checks for events and returns a tuple describing the event if there is one,
/// otherwise returns None.
///
///     * **Returns:**
///
///         * ``None`` or a ``tuple`` describing the event
///
///     * **Event Types:**
///

static mp_obj_t s3lcd_poll_event(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    SDL_Event event;
    const char *keyname = "";

    self->auto_poll_events = false;

    if (SDL_PollEvent(&event)) {

        switch (event.type) {
            case SDL_KEYDOWN:
            case SDL_KEYUP:

                ///       - SDL_KEYDOWN or SDL_KEYUP
                ///
                ///        +---------------+------------+----------------------------------------+
                ///        | Index         | Item       | Description                            |
                ///        +===============+============+========================================+
                ///        | sdl.EVENT     | event_type | SDL_KEYDOWN or SDL_KEYUP               |
                ///        +---------------+------------+----------------------------------------+
                ///        | sdl.KEYNAME   | keyname    | name of the key pressed or released    |
                ///        +---------------+------------+----------------------------------------+
                ///        | sdl.MOD       | mod        | status of modifier keys (shift, ctrl,  |
                ///        |               |            | alt, etc.)                             |
                ///        +---------------+------------+----------------------------------------+
                ///

                keyname = SDL_GetKeyName(event.key.keysym.sym);
                mp_obj_t result[3] = {
                    mp_obj_new_int(event.type),
                    mp_obj_new_str(keyname, strlen(keyname)),
                    mp_obj_new_int(event.key.keysym.mod)
                };
                return mp_obj_new_tuple(3, result);

            case SDL_MOUSEMOTION:

                ///       - SDL_MOUSEMOTION
                ///
                ///        Tuple: (event_type, x, y, xrel, yrel, state)
                ///
                ///        +---------------+------------+------------------------------------+
                ///        | Index         | Item       | Description                        |
                ///        +===============+============+====================================+
                ///        | sdl.EVENT     | event_type | SDL_MOUSEMOTION                    |
                ///        +---------------+------------+------------------------------------+
                ///        | sdl.X         | x          | coordinates of the mouse           |
                ///        +---------------+------------+------------------------------------+
                ///        | sdl.Y         | y          | coordinates of the mouse           |
                ///        +---------------+------------+------------------------------------+
                ///        | sdl.XREL      | xrel       | relative motion in the X direction |
                ///        +---------------+------------+------------------------------------+
                ///        | sdl.YREL      | yrel       | relative motion in the Y direction |
                ///        +---------------+------------+------------------------------------+
                ///        | sdl.STATE     | state      | state of the mouse buttons         |
                ///        +---------------+------------+------------------------------------+
                ///

            {
                mp_obj_t mouse_motion[6] = {
                    mp_obj_new_int(event.type),
                    mp_obj_new_int(event.motion.x / self->x_scale),
                    mp_obj_new_int(event.motion.y / self->y_scale),
                    mp_obj_new_int(event.motion.xrel / self->x_scale),
                    mp_obj_new_int(event.motion.yrel / self->y_scale),
                    mp_obj_new_int(event.motion.state)
                };
                return mp_obj_new_tuple(6, mouse_motion);
            }

            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP:

                ///       - SDL_MOUSEBUTTONDOWN or SDL_MOUSEBUTTONUP
                ///
                ///        Tuple: (event_type, x, y, button)
                ///
                ///        +---------------+------------+------------------------------------------+
                ///        | Index         | Item       | Description                              |
                ///        +===============+============+==========================================+
                ///        | sdl.EVENT     | event_type | SDL_MOUSEBUTTONDOWN or SDL_MOUSEBUTTONUP |
                ///        +---------------+------------+------------------------------------------+
                ///        | sdl.X         | x          | coordinates of the mouse                 |
                ///        +---------------+------------+------------------------------------------+
                ///        | sdl.Y         | y          | coordinates of the mouse                 |
                ///        +---------------+------------+------------------------------------------+
                ///        | sdl.BUTTON    | button     | button pressed or released               |
                ///        +---------------+------------+------------------------------------------+
                ///

            {
                mp_obj_t mouse_button[4] = {
                    mp_obj_new_int(event.type),
                    mp_obj_new_int(event.button.x / self->x_scale),
                    mp_obj_new_int(event.button.y / self->y_scale),
                    mp_obj_new_int(event.button.button)
                };
                return mp_obj_new_tuple(4, mouse_button);
            }

            case SDL_MOUSEWHEEL:

                ///       - SDL_MOUSEWHEEL
                ///
                ///        Tuple: (event_type, x, y, direction)
                ///
                ///        +---------------+------------+------------------------------------+
                ///        | Index         | Item       | Description                        |
                ///        +===============+============+====================================+
                ///        | sdl.EVENT     | event_type | SDL_MOUSEWHEEL                     |
                ///        +---------------+------------+------------------------------------+
                ///        | sdl.X         | x          | amount scrolled horizontally       |
                ///        +---------------+------------+------------------------------------+
                ///        | sdl.Y         | y          | amount scrolled vertically         |
                ///        +---------------+------------+------------------------------------+
                ///        | sdl.DIRECTION | direction  | direction of the scroll            |
                ///        +---------------+------------+------------------------------------+
                ///

            {
                mp_obj_t mouse_wheel[8] = {
                    mp_obj_new_int(event.type),
                    mp_obj_new_int(event.wheel.x / self->x_scale),
                    mp_obj_new_int(event.wheel.y / self->x_scale),
                    mp_obj_new_int(event.wheel.direction),
                };
                return mp_obj_new_tuple(8, mouse_wheel);
            }

            case SDL_QUIT:

                ///       - SDL_QUIT -- window close event raises SystemExit

                mp_raise_msg(&mp_type_SystemExit, MP_ERROR_TEXT("Window closed"));
                break;
        }

        ///
        ///       - ALL others events return a tuple containing the integer (event_type) id of the event
        ///
        ///        Tuple: (event_type)
        ///
        ///        +---------------+------------+-----------------------+
        ///        | Index         | Item       | Description           |
        ///        +===============+============+=======================+
        ///        | sdl.EVENT     | event_type | integer event_type id |
        ///        +---------------+------------+-----------------------+
        ///

        mp_obj_t event_type[1] = {
            mp_obj_new_int(event.type)
        };

        return mp_obj_new_tuple(1, event_type);
    } else {
        return mp_const_none;
    }
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_poll_event_obj, 1, 1, s3lcd_poll_event);

/// #### .save()
/// Save the famebuf to a BMP file.
///
/// Parameters
/// - filename: string
///
/// Example

static mp_obj_t s3lcd_save(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);


    if (!self->win) mp_raise_ValueError(MP_ERROR_TEXT("call init() first"));
    if (SDL_RenderCopy(self->renderer, self->texture, NULL, NULL)) {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("cannot copy frame"));
    }
    save_frame(self, mp_obj_str_get_str(args[1]));
    return mp_const_none;
}

static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_save_obj, 2, 2, s3lcd_save);

/// #### .vscrdef(tfa, height, bfa)
/// Set the vertical scrolling parameters.
///
/// Parameters
/// - tfa is the top fixed area in pixels. The top fixed area is the upper portion of the display frame buffer that will not be scrolled.
/// - height is the total height in pixels of the area scrolled.
/// - bfa is the bottom fixed area in pixels. The bottom fixed area is the lower portion of the display frame buffer that will not be scrolled.
///

static mp_obj_t s3lcd_vscrdef(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    mp_int_t top = mp_obj_get_int(args[1]), rows = mp_obj_get_int(args[2]);
    mp_int_t bottom = mp_obj_get_int(args[3]);
    if (top < 0 || top >= self->height || rows < 1 || rows > self->height ||
        bottom < 0 || bottom != self->height - rows - top) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid scroll region"));
    }
    self->top = top;
    self->rows = rows;
    self->offset = 0;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_vscrdef_obj, 4, 4, s3lcd_vscrdef);

/// #### .vscsad(vssa)
/// Set the vertical scroll address.
///
/// Parameters
///   vssa is the vertical scroll start address in pixels. The vertical scroll start address is
///   the line in the frame buffer that will be the first line shown after the TFA.
///
/// Example

static mp_obj_t s3lcd_vscsad(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    self->offset = mod(mp_obj_get_int(args[1]) % self->rows - self->top, self->rows);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_vscsad_obj, 2, 2, s3lcd_vscsad);

///
/// #### .deinit()
/// Close SDL resources. Existing framebuffer views remain valid.

static mp_obj_t s3lcd_deinit(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (self->win) release_window(self);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_deinit_obj, 1, 1, s3lcd_deinit);

    // Scancode helper
    static mp_obj_t s3lcd_scancode_from_name(mp_obj_t name_in) {
        const char *s = mp_obj_str_get_str(name_in);
        int sc = SDL_GetScancodeFromName(s);
        return mp_obj_new_int(sc);
    }
    static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_scancode_from_name_obj, s3lcd_scancode_from_name);

    static mp_obj_t s3lcd_get_mouse(mp_obj_t self_in) {
        (void)self_in;
        mp_obj_t items[2];
        items[0] = mp_obj_new_int(s3lcd_mouse_x);
        items[1] = mp_obj_new_int(s3lcd_mouse_y);
        return mp_obj_new_tuple(2, items);
    }
    static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_get_mouse_obj, s3lcd_get_mouse);

//
// Helper function to get the currently running script name
//

static const char *get_current_script_name(void) {

    mp_obj_dict_t *globals = mp_globals_get();
    mp_map_elem_t *elem = mp_map_lookup(
        &globals->map,
        MP_OBJ_NEW_QSTR(MP_QSTR___file__),
        MP_MAP_LOOKUP
    );

    if (elem == NULL || !mp_obj_is_str(elem->value)) {
        return NULL;
    }

    const char *path = mp_obj_str_get_str(elem->value);

    const char *base = path;
    for (const char *p = path; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }

    return base;
}

static s3lcd_obj_t *opened(mp_obj_t obj) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(obj);
    if (!self->win) {
        mp_raise_ValueError(MP_ERROR_TEXT("call init() first"));
    }
    return self;
}

static mp_obj_t lcd_poll(mp_obj_t obj) {
    s3lcd_obj_t *self = opened(obj);
    self->auto_poll_events = false;
    SDL_Event e;
    while (!self->closed && SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) {
            self->closed = true;
        } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_EXPOSED) {
            s3lcd_show(1, &obj);
        } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            return mp_obj_new_str_from_cstr(SDL_GetKeyName(e.key.keysym.sym));
        }
    }
    return self->closed ? MP_OBJ_NEW_QSTR(MP_QSTR_Quit) : mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(lcd_poll_obj, lcd_poll);

static mp_obj_t lcd_title(mp_obj_t obj, mp_obj_t text) {
    SDL_SetWindowTitle(opened(obj)->win, mp_obj_str_get_str(text));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(lcd_title_obj, lcd_title);

// Consume events and return one coherent snapshot, including short button taps.
static mp_obj_t lcd_controls(mp_obj_t obj) {
    s3lcd_obj_t *self = opened(obj);
    self->auto_poll_events = false;
    if (!self->input) {
        if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
            mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("SDL input: %s"), SDL_GetError());
        }
        self->input = true;
        self->scan = true;
    }
    bool close = false;
    uint32_t buttons = 0;
    uint8_t keys[SDL_NUM_SCANCODES] = {0};
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) {
            close = true;
        } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_EXPOSED) {
            s3lcd_show(1, &obj);
        } else if (e.type == SDL_CONTROLLERDEVICEADDED) {
            self->scan = true;
        } else if (e.type == SDL_CONTROLLERBUTTONDOWN && self->pad && e.cbutton.button < 24 &&
            e.cbutton.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(self->pad))) {
            buttons |= 1u << e.cbutton.button;
        } else if (e.type == SDL_KEYDOWN && !e.key.repeat && (unsigned)e.key.keysym.scancode < SDL_NUM_SCANCODES) {
            keys[e.key.keysym.scancode] = 1;
        }
    }
    if (self->pad && !SDL_GameControllerGetAttached(self->pad)) {
        SDL_GameControllerClose(self->pad);
        self->pad = NULL;
        self->scan = true;
        buttons = 0;
    }
    if (self->scan && !self->pad) {
        for (int i = 0; i < SDL_NumJoysticks() && !self->pad; ++i) {
            if (SDL_IsGameController(i)) {
                self->pad = SDL_GameControllerOpen(i);
            }
        }
        self->scan = false;
    }
    int count;
    const uint8_t *held = SDL_GetKeyboardState(&count);
    mp_obj_t names = mp_obj_new_list(0, NULL);
    for (int i = 1; i < MIN(count, SDL_NUM_SCANCODES); ++i) {
        if (keys[i] || held[i]) {
            mp_obj_list_append(names, mp_obj_new_str_from_cstr(SDL_GetScancodeName(i)));
        }
    }
    mp_obj_t sample[11];
    const char *name = self->pad ? SDL_GameControllerName(self->pad) : NULL;
    sample[0] = self->pad ? mp_obj_new_str_from_cstr(name ? name : "Gamepad") : mp_const_none;
    if (self->pad) {
        for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX && i < 24; ++i) {
            buttons |= (uint32_t)SDL_GameControllerGetButton(self->pad, i) << i;
        }
    }
    sample[1] = MP_OBJ_NEW_SMALL_INT(buttons);
    for (int i = 0; i < 6; ++i) {
        int value = self->pad ? SDL_GameControllerGetAxis(self->pad, i) : 0;
        sample[2 + i] = MP_OBJ_NEW_SMALL_INT(value);
    }
    sample[8] = names;
    sample[9] = mp_obj_new_bool(close);
    sample[10] = mp_obj_new_bool(SDL_GetWindowFlags(self->win) & SDL_WINDOW_INPUT_FOCUS);
    return mp_obj_new_tuple(MP_ARRAY_SIZE(sample), sample);
}
static MP_DEFINE_CONST_FUN_OBJ_1(lcd_controls_obj, lcd_controls);


static mp_int_t lcd_buffer(mp_obj_t obj, mp_buffer_info_t *buf, mp_uint_t flags) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(obj);
    return mp_get_buffer(self->pixels, buf, flags) ? 0 : 1;
}

static mp_obj_t lcd_pipeline(mp_obj_t obj, mp_obj_t draw, mp_obj_t count) {
    mp_int_t frames = mp_obj_get_int(count);
    if (frames < 1) mp_raise_ValueError(MP_ERROR_TEXT("expected positive frame count"));
    for (mp_int_t i = 0; i < frames; i++) {
        mp_call_function_0(draw);
        s3lcd_show(1, &obj);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_3(lcd_pipeline_obj, lcd_pipeline);

static mp_obj_t lcd_show_scroll_dma(size_t n, const mp_obj_t *args) {
    s3lcd_show(1, args);
    return s3lcd_scroll(n, args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_show_scroll_dma_obj, 3, 4, lcd_show_scroll_dma);

static mp_obj_t lcd_map_bits(size_t n, const mp_obj_t *args) {
    mp_obj_t method_args[6] = {mp_const_none};
    memcpy(method_args + 1, args, n * sizeof(mp_obj_t));
    return s3lcd_map_bitarray_to_rgb565(n + 1, method_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(lcd_map_bits_obj, 3, 5, lcd_map_bits);

static const mp_rom_map_elem_t s3lcd_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_controls), MP_ROM_PTR(&lcd_controls_obj)},
    {MP_ROM_QSTR(MP_QSTR_title), MP_ROM_PTR(&lcd_title_obj)},
    {MP_ROM_QSTR(MP_QSTR_poll), MP_ROM_PTR(&lcd_poll_obj)},
    {MP_ROM_QSTR(MP_QSTR___del__), MP_ROM_PTR(&s3lcd_deinit_obj)},
    {MP_ROM_QSTR(MP_QSTR_scroll_dma), MP_ROM_PTR(&s3lcd_scroll_obj)},
    {MP_ROM_QSTR(MP_QSTR_show_scroll_dma), MP_ROM_PTR(&lcd_show_scroll_dma_obj)},
    {MP_ROM_QSTR(MP_QSTR_pipeline), MP_ROM_PTR(&lcd_pipeline_obj)},
    {MP_ROM_QSTR(MP_QSTR_write), MP_ROM_PTR(&s3lcd_write_obj)},
    {MP_ROM_QSTR(MP_QSTR_write_len), MP_ROM_PTR(&s3lcd_write_len_obj)},
    {MP_ROM_QSTR(MP_QSTR_reset), MP_ROM_PTR(&s3lcd_reset_obj)},
    {MP_ROM_QSTR(MP_QSTR_map_bitarray_to_rgb565), MP_ROM_PTR(&s3lcd_map_bitarray_to_rgb565_obj)},
    {MP_ROM_QSTR(MP_QSTR_init), MP_ROM_PTR(&s3lcd_init_obj)},
    {MP_ROM_QSTR(MP_QSTR_pixel), MP_ROM_PTR(&s3lcd_pixel_obj)},
    {MP_ROM_QSTR(MP_QSTR_line), MP_ROM_PTR(&s3lcd_line_obj)},
    {MP_ROM_QSTR(MP_QSTR_blit_buffer), MP_ROM_PTR(&s3lcd_blit_buffer_obj)},
    {MP_ROM_QSTR(MP_QSTR_draw), MP_ROM_PTR(&s3lcd_draw_obj)},
    {MP_ROM_QSTR(MP_QSTR_draw_len), MP_ROM_PTR(&s3lcd_draw_len_obj)},
    {MP_ROM_QSTR(MP_QSTR_bitmap), MP_ROM_PTR(&s3lcd_bitmap_obj)},
    {MP_ROM_QSTR(MP_QSTR_fill_rect), MP_ROM_PTR(&s3lcd_fill_rect_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear), MP_ROM_PTR(&s3lcd_clear_obj)},
    {MP_ROM_QSTR(MP_QSTR_fill), MP_ROM_PTR(&s3lcd_fill_obj)},
    {MP_ROM_QSTR(MP_QSTR_hline), MP_ROM_PTR(&s3lcd_hline_obj)},
    {MP_ROM_QSTR(MP_QSTR_vline), MP_ROM_PTR(&s3lcd_vline_obj)},
    {MP_ROM_QSTR(MP_QSTR_fill_circle), MP_ROM_PTR(&s3lcd_fill_circle_obj)},
    {MP_ROM_QSTR(MP_QSTR_circle), MP_ROM_PTR(&s3lcd_circle_obj)},
    {MP_ROM_QSTR(MP_QSTR_arc), MP_ROM_PTR(&s3lcd_arc_obj)},
    {MP_ROM_QSTR(MP_QSTR_fill_arc), MP_ROM_PTR(&s3lcd_fill_arc_obj)},
    {MP_ROM_QSTR(MP_QSTR_rect), MP_ROM_PTR(&s3lcd_rect_obj)},
    {MP_ROM_QSTR(MP_QSTR_text), MP_ROM_PTR(&s3lcd_text_obj)},
    {MP_ROM_QSTR(MP_QSTR_rotation), MP_ROM_PTR(&s3lcd_rotation_obj)},
    {MP_ROM_QSTR(MP_QSTR_width), MP_ROM_PTR(&s3lcd_width_obj)},
    {MP_ROM_QSTR(MP_QSTR_height), MP_ROM_PTR(&s3lcd_height_obj)},
    {MP_ROM_QSTR(MP_QSTR_scroll), MP_ROM_PTR(&s3lcd_scroll_obj)},
    {MP_ROM_QSTR(MP_QSTR_jpg), MP_ROM_PTR(&s3lcd_jpg_obj)},
    {MP_ROM_QSTR(MP_QSTR_jpg_decode), MP_ROM_PTR(&s3lcd_jpg_decode_obj)},
    {MP_ROM_QSTR(MP_QSTR_png), MP_ROM_PTR(&s3lcd_png_obj)},
    {MP_ROM_QSTR(MP_QSTR_png_write), MP_ROM_PTR(&s3lcd_png_write_obj)},
    {MP_ROM_QSTR(MP_QSTR_polygon_center), MP_ROM_PTR(&s3lcd_polygon_center_obj)},
    {MP_ROM_QSTR(MP_QSTR_polygon), MP_ROM_PTR(&s3lcd_polygon_obj)},
    {MP_ROM_QSTR(MP_QSTR_fill_polygon), MP_ROM_PTR(&s3lcd_fill_polygon_obj)},
    {MP_ROM_QSTR(MP_QSTR_show), MP_ROM_PTR(&s3lcd_show_obj)},
    {MP_ROM_QSTR(MP_QSTR_poll_event), MP_ROM_PTR(&s3lcd_poll_event_obj)},
    {MP_ROM_QSTR(MP_QSTR_save), MP_ROM_PTR(&s3lcd_save_obj)},
    {MP_ROM_QSTR(MP_QSTR_vscrdef), MP_ROM_PTR(&s3lcd_vscrdef_obj)},
    {MP_ROM_QSTR(MP_QSTR_vscsad), MP_ROM_PTR(&s3lcd_vscsad_obj)},
    {MP_ROM_QSTR(MP_QSTR_deinit), MP_ROM_PTR(&s3lcd_deinit_obj)},
    {MP_ROM_QSTR(MP_QSTR_scancode_from_name), MP_ROM_PTR(&s3lcd_scancode_from_name_obj)},
    {MP_ROM_QSTR(MP_QSTR_get_mouse), MP_ROM_PTR(&s3lcd_get_mouse_obj)},

};
static MP_DEFINE_CONST_DICT(s3lcd_locals_dict, s3lcd_locals_dict_table);
/* methods end */


MP_DEFINE_CONST_OBJ_TYPE(
    s3lcd_type,
    MP_QSTR_ESPLCD,
    MP_TYPE_FLAG_NONE,
    buffer, lcd_buffer,
    print, s3lcd_print,
    make_new, s3lcd_make_new,
    locals_dict, &s3lcd_locals_dict);

mp_obj_t s3lcd_make_new(
    const mp_obj_type_t *type,
    size_t n_args,
    size_t n_kw,
    const mp_obj_t *all_args) {
    enum {
        ARG_width,
        ARG_height,
        ARG_scale,
        ARG_x,
        ARG_y,
        ARG_x_scale,
        ARG_y_scale,
        ARG_title,
        ARG_window_flags,
        ARG_render_flags,
        ARG_options,
    };

    static const mp_arg_t allowed_args[] = {
        {MP_QSTR_width, MP_ARG_INT | MP_ARG_REQUIRED, {.u_int = TFT_WIDTH}},
        {MP_QSTR_height, MP_ARG_INT | MP_ARG_REQUIRED, {.u_int = TFT_HEIGHT}},
        {MP_QSTR_scale, MP_ARG_INT, {.u_int = 1}},
        {MP_QSTR_x, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = SDL_WINDOWPOS_CENTERED}},
        {MP_QSTR_y, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = SDL_WINDOWPOS_CENTERED}},
        {MP_QSTR_x_scale, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = -1}},
        {MP_QSTR_y_scale, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = -1}},
        {MP_QSTR_title, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = MP_OBJ_NULL}},
        {MP_QSTR_window_flags, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = SDL_WINDOW_SHOWN}},
        {MP_QSTR_render_flags, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = 0}},
        {MP_QSTR_options, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = 0}},
    };

    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all_kw_array(n_args, n_kw, all_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    // Get the currently running script name if any
    const char *title = get_current_script_name();

    if (title == NULL || title[0] == '\0') {
        title = "MicroPython";
    }

    mp_int_t w = args[ARG_width].u_int, h = args[ARG_height].u_int;
    mp_int_t scale = args[ARG_scale].u_int;
    mp_int_t sx = args[ARG_x_scale].u_int, sy = args[ARG_y_scale].u_int;
    if (sx == -1) sx = scale;
    if (sy == -1) sy = scale;
    if (scale < 1 || scale > 16 || sx < 1 || sx > 16 || sy < 1 || sy > 16 ||
        w < 1 || h < 1 || w > 8192 / sx || h > 8192 / sy) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid display size or scale"));
    }
    s3lcd_obj_t *self = mp_obj_malloc_with_finaliser(s3lcd_obj_t, type);
    memset(self, 0, sizeof(*self));
    self->base.type = type;
    self->rows = h;
    self->width = args[ARG_width].u_int;
    self->height = args[ARG_height].u_int;
    self->x = args[ARG_x].u_int;
    self->y = args[ARG_y].u_int;
    self->x_scale = sx;
    self->y_scale = sy;
    self->title_obj = args[ARG_title].u_obj;
    if (!self->title_obj) self->title_obj = mp_obj_new_str_from_cstr(title);
    self->title = mp_obj_str_get_str(self->title_obj);
    self->window_flags = args[ARG_window_flags].u_int;
    self->render_flags = args[ARG_render_flags].u_int;
    self->options = args[ARG_options].u_int & 0xff;
    self->screen_shot_counter = 0;
    self->last_show_ms = 0;
    self->scanline_ringbuf = NULL;
    self->palette = NULL;
    self->trans_palette = NULL;
    self->gamma_table = NULL;

    self->frame_buffer_size = self->width * self->height * 2;
    self->pixels = mp_call_function_1(MP_OBJ_FROM_PTR(&mp_type_bytearray),
        MP_OBJ_NEW_SMALL_INT(self->frame_buffer_size));
    mp_buffer_info_t buf;
    mp_get_buffer_raise(self->pixels, &buf, MP_BUFFER_WRITE);
    self->frame_buffer = buf.buf;
    return MP_OBJ_FROM_PTR(self);
}

    // Forward declare the pin ioctl function so the protocol struct can reference it.
    mp_uint_t sdl_pin_ioctl(mp_obj_t self_in, mp_uint_t request, mp_uint_t arg, int *errcode);

    // Pin protocol
    const mp_pin_p_t sdl_pin_p = {
        .ioctl = sdl_pin_ioctl,
    };

    const mp_obj_type_t mp_sdl_pin_type;


/// ###  Pin(id, mode=Pin.IN, pull=-1, value=None, drive=0, alt=-1)
/// Configure Virtual I/O pins.
///
///     * **Required Parameters:**
///         * ``id``: (int) pin id number
///
///     * **Optional Parameters:**
///         * ``mode``: specifies the pin mode, Currently only Pin.IN is supported.
///         * ``pull``: specifies if the pin has a pull resistor attached.
///             - ``None`` -
///             - ``Pin.PULL_UP`` -  Pull up resistor enabled.
///             - ``Pin.PULL_DOWN`` - Pull down resistor enabled.
///         * ``value``: unsupported
///         * ``drive``: unsupported
///         * ``alt``: unsupported

mp_obj_t mp_sdl_pin_make_new(
    const mp_obj_type_t *type,
    size_t n_args,
    size_t n_kw,
    const mp_obj_t *all_args) {
    enum {
        ARG_id, ARG_mode, ARG_pull, ARG_value, ARG_alt
    };
    static const mp_arg_t allowed_args[] = {
        {MP_QSTR_id,    MP_ARG_INT,                  {.u_int = 0 }},
        {MP_QSTR_mode,  MP_ARG_OBJ,                  {.u_int = 0 }},
        {MP_QSTR_pull,  MP_ARG_OBJ,                  {.u_int = 0 }},
        {MP_QSTR_value, MP_ARG_KW_ONLY | MP_ARG_INT, {.u_int = 0 }},
        {MP_QSTR_alt,   MP_ARG_KW_ONLY | MP_ARG_INT, {.u_int = 0}},
    };

    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all_kw_array(n_args, n_kw, all_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    mp_sdl_pin_obj_t *self = m_new_obj(mp_sdl_pin_obj_t);
    self->base.type = &mp_sdl_pin_type;
    self->pin_id = args[ARG_id].u_int;
    self->key_bind = SDL_SCANCODE_UNKNOWN;
    self->mouse_bind = 0;
    self->pull = args[ARG_pull].u_int;
    return MP_OBJ_FROM_PTR(self);
}

//
// Print implementation for SdlPin
//

void mp_sdl_pin_print(mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind) {
    (void)kind;
    mp_sdl_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_printf(print, "SdlPin(pin_id=%d, key_bind=%d, mouse_bind=%d, pull=%d)", self->pin_id, self->key_bind, self->mouse_bind, self->pull);
}

//
// Virtual Pin methods
//

/// ####  Pin.value(value)
/// Sets or returns the current value of the virual pin.
///
///     * **Optional Parameters:**
///         * ``value``: Unsupported. Currently only input pins are supported.
///

static mp_obj_t mp_sdl_pin_value(size_t n_args, const mp_obj_t *args) {
    if (n_args == 2) {
        int v = mp_obj_get_int(args[1]);
        (void)v;
        return mp_const_none;
    }
    int err = 0;
    mp_uint_t res = sdl_pin_ioctl(args[0], MP_PIN_READ, 0, &err);
    return mp_obj_new_int((int)res);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(mp_sdl_pin_value_obj, 1, 2, mp_sdl_pin_value);


/// ####  Pin.init(id, mode=Pin.IN, pull=-1, value=None, drive=0, alt=-1)
/// Re-initializes the I/O pin with the given parameters.
///
///     * **Required Parameters:**
///         * ``id``: (int) pin id number
///
///     * **Optional Parameters:**
///         * ``mode``: specifies the pin mode, Currently only Pin.IN is supported.
///         * ``pull``: specifies if the pin has a pull resistor attached.
///             - ``None`` -
///             - ``Pin.PULL_UP`` -  Pull up resistor enabled.
///             - ``Pin.PULL_DOWN`` - Pull down resistor enabled.
///         * ``value``: unsupported
///         * ``drive``: unsupported
///         * ``alt``: unsupported
///
///     * **Returns:**
///         * ``None``
///

static mp_obj_t mp_sdl_pin_init(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw) {
    mp_sdl_pin_obj_t *self = MP_OBJ_TO_PTR(pos_args[0]);

    // positional: pos_args[1] may be mode, pos_args[2] may be pull
    if (n_args > 2) {
        // pos_args includes self at index 0
        self->pull = mp_obj_get_int(pos_args[2]);
        return mp_const_none;
    }

    // keywords: look up 'pull' in kw map if provided
    if (kw != NULL) {
        mp_map_elem_t *elem = mp_map_lookup(kw, MP_OBJ_NEW_QSTR(MP_QSTR_pull), MP_MAP_LOOKUP);
        if (elem != NULL && elem->value != MP_OBJ_NULL) {
            self->pull = mp_obj_get_int(elem->value);
        }
    }

    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_KW(mp_sdl_pin_init_obj, 1, mp_sdl_pin_init);


/// ####  Pin.deinit(id)
/// Disables the specified virual pin.
///
///     * **Required Parameters:**
///         * ``id``: Virutal pPin to disable.
///

static mp_obj_t mp_sdl_pin_deinit(mp_obj_t self_in) {
    (void)self_in;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(mp_sdl_pin_deinit_obj, mp_sdl_pin_deinit);

/// ####  Pin.bind_key(id)
/// Binds the virtual pin to a keyobard button using it's SDL2 Keyname or Scancode.
///
///     * **Required Parameters:**
///         * ``id``: Virutal pPin to disable.
///         * ``key`` : SDL2 Keyname or Scancode.
///

static mp_obj_t mp_sdl_pin_bind_key(mp_obj_t self_in, mp_obj_t key_obj) {
    mp_sdl_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);
    SDL_Scancode new_sc = SDL_SCANCODE_UNKNOWN;
    if (mp_obj_is_str(key_obj)) {
        const char *s = mp_obj_str_get_str(key_obj);
        new_sc = SDL_GetScancodeFromName(s);
        if (new_sc == SDL_SCANCODE_UNKNOWN) {
            // Try interpreting as a key name to get a keycode, then scancode
            SDL_Keycode kc = SDL_GetKeyFromName(s);
            if (kc != SDLK_UNKNOWN) {
                new_sc = SDL_GetScancodeFromKey(kc);
            }
        }
        if (new_sc == SDL_SCANCODE_UNKNOWN) {
            // Try normalized form (capitalize first letter, rest lowercase)
            size_t len = strlen(s);
            if (len > 0 && len < 64) {
                char tmp[64];
                tmp[0] = toupper((unsigned char)s[0]);
                for (size_t i = 1; i < len && i < sizeof(tmp)-1; ++i) tmp[i] = tolower((unsigned char)s[i]);
                tmp[len] = '\0';
                new_sc = SDL_GetScancodeFromName(tmp);
                if (new_sc == SDL_SCANCODE_UNKNOWN) {
                    SDL_Keycode kc2 = SDL_GetKeyFromName(tmp);
                    if (kc2 != SDLK_UNKNOWN) new_sc = SDL_GetScancodeFromKey(kc2);
                }
            }
        }
    } else {
        new_sc = (SDL_Scancode)mp_obj_get_int(key_obj);
    }
    // update global active bind count
    if (self->key_bind == SDL_SCANCODE_UNKNOWN && new_sc != SDL_SCANCODE_UNKNOWN) {
        s3lcd_active_pin_bind_count++;
    } else if (self->key_bind != SDL_SCANCODE_UNKNOWN && new_sc == SDL_SCANCODE_UNKNOWN) {
        if (s3lcd_active_pin_bind_count > 0) s3lcd_active_pin_bind_count--;
    }
    self->key_bind = new_sc;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(mp_sdl_pin_bind_key_obj, mp_sdl_pin_bind_key);


/// ####  Pin.bind_mouse(id)
/// Binds the virtual pin to a mouse button.
///
///     * **Required Parameters:**
///         * ``id``: Virutal pPin to disable.
///         * ``button`` : Mouse button number.
///

static mp_obj_t mp_sdl_pin_bind_mouse(mp_obj_t self_in, mp_obj_t btn_obj) {
    mp_sdl_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);
    int new_btn = mp_obj_get_int(btn_obj);
    if (self->mouse_bind == 0 && new_btn != 0) {
        s3lcd_active_pin_bind_count++;
    } else if (self->mouse_bind != 0 && new_btn == 0) {
        if (s3lcd_active_pin_bind_count > 0) s3lcd_active_pin_bind_count--;
    }
    self->mouse_bind = new_btn;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(mp_sdl_pin_bind_mouse_obj, mp_sdl_pin_bind_mouse);


/// ####  Pin.pull(pull)
/// Get or set the virtual I/O pin's pull state.
///
///     * **Optional Parameters:**
///         * ``pull``: New pull state
///             - ``None``
///             - ``Pin.PULL_UP``
///             - ``Pin.PULL_DOWN``
///
///     * **Retruns**
///         * The current pins pull setting if no parameter given.

static mp_obj_t mp_sdl_pin_set_pull(mp_obj_t self_in, mp_obj_t pull_obj) {
    mp_sdl_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);
    self->pull = mp_obj_get_int(pull_obj);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(mp_sdl_pin_set_pull_obj, mp_sdl_pin_set_pull);

static mp_obj_t mp_sdl_pin_info(mp_obj_t self_in) {
    mp_sdl_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_obj_t items[3];
    items[0] = mp_obj_new_int(self->pull);
    items[1] = mp_obj_new_int((int)self->key_bind);
    items[2] = mp_obj_new_int(self->mouse_bind);
    return mp_obj_new_tuple(3, items);
}
static MP_DEFINE_CONST_FUN_OBJ_1(mp_sdl_pin_info_obj, mp_sdl_pin_info);


static const mp_rom_map_elem_t mp_sdl_pin_locals_dict_table[] = {
    { MP_ROM_QSTR(MP_QSTR_value), MP_ROM_PTR(&mp_sdl_pin_value_obj) },
    { MP_ROM_QSTR(MP_QSTR_init), MP_ROM_PTR(&mp_sdl_pin_init_obj) },
    { MP_ROM_QSTR(MP_QSTR_deinit), MP_ROM_PTR(&mp_sdl_pin_deinit_obj) },
    { MP_ROM_QSTR(MP_QSTR_bind_key), MP_ROM_PTR(&mp_sdl_pin_bind_key_obj) },
    { MP_ROM_QSTR(MP_QSTR_bind_mouse), MP_ROM_PTR(&mp_sdl_pin_bind_mouse_obj) },
    { MP_ROM_QSTR(MP_QSTR_set_pull), MP_ROM_PTR(&mp_sdl_pin_set_pull_obj) },
    { MP_ROM_QSTR(MP_QSTR_info), MP_ROM_PTR(&mp_sdl_pin_info_obj) },
    { MP_ROM_QSTR(MP_QSTR_IN), MP_ROM_INT(0) },
    { MP_ROM_QSTR(MP_QSTR_OUT), MP_ROM_INT(1) },
    { MP_ROM_QSTR(MP_QSTR_PULL_NONE), MP_ROM_INT(0) },
    { MP_ROM_QSTR(MP_QSTR_PULL_UP), MP_ROM_INT(1) },
    { MP_ROM_QSTR(MP_QSTR_PULL_DOWN), MP_ROM_INT(2) },
};
static MP_DEFINE_CONST_DICT(mp_sdl_pin_locals_dict, mp_sdl_pin_locals_dict_table);

MP_DEFINE_CONST_OBJ_TYPE(
    mp_sdl_pin_type,
    MP_QSTR_SdlPin,
    MP_TYPE_FLAG_NONE,
    print, mp_sdl_pin_print,
    make_new, mp_sdl_pin_make_new,
    protocol, &sdl_pin_p,
    locals_dict, &mp_sdl_pin_locals_dict);

static const mp_rom_map_elem_t s3lcd_module_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_OBJ_NEW_QSTR(MP_QSTR_s3lcd)},
    {MP_ROM_QSTR(MP_QSTR_color565), (mp_obj_t)&s3lcd_color565_obj},
    {MP_ROM_QSTR(MP_QSTR_map_bitarray_to_rgb565), (mp_obj_t)&lcd_map_bits_obj},
    {MP_ROM_QSTR(MP_QSTR_ESPLCD), (mp_obj_t)&s3lcd_type},
    {MP_ROM_QSTR(MP_QSTR_Display), (mp_obj_t)&s3lcd_type},

    {MP_ROM_QSTR(MP_QSTR_SDL_WINDOWPOS_UNDEFINED), MP_ROM_INT(SDL_WINDOWPOS_UNDEFINED)},
    {MP_ROM_QSTR(MP_QSTR_SDL_WINDOWPOS_CENTERED), MP_ROM_INT(SDL_WINDOWPOS_CENTERED)},
    {MP_ROM_QSTR(MP_QSTR_SDL_WINDOW_SHOWN), MP_ROM_INT(SDL_WINDOW_SHOWN)},
    {MP_ROM_QSTR(MP_QSTR_SDL_WINDOW_BORDERLESS), MP_ROM_INT(SDL_WINDOW_BORDERLESS)},

    {MP_ROM_QSTR(MP_QSTR_SDL_RENDERER_ACCELERATED), MP_ROM_INT(SDL_RENDERER_ACCELERATED)},
    {MP_ROM_QSTR(MP_QSTR_SDL_RENDERER_PRESENTVSYNC), MP_ROM_INT(SDL_RENDERER_PRESENTVSYNC)},

    // SDL_MOUSEMOTION: (TYPE, X, Y, XREL, YREL, STATE)
    {MP_ROM_QSTR(MP_QSTR_SDL_MOUSEMOTION), MP_ROM_INT(SDL_MOUSEMOTION)},
    {MP_ROM_QSTR(MP_QSTR_X), MP_ROM_INT(1)},
    {MP_ROM_QSTR(MP_QSTR_Y), MP_ROM_INT(2)},
    {MP_ROM_QSTR(MP_QSTR_XREL), MP_ROM_INT(3)},
    {MP_ROM_QSTR(MP_QSTR_YREL), MP_ROM_INT(4)},
    {MP_ROM_QSTR(MP_QSTR_STATE), MP_ROM_INT(5)},

    // SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP: (TYPE, X, Y, BUTTON)
    {MP_ROM_QSTR(MP_QSTR_SDL_MOUSEBUTTONDOWN), MP_ROM_INT(SDL_MOUSEBUTTONDOWN)},
    {MP_ROM_QSTR(MP_QSTR_SDL_MOUSEBUTTONUP), MP_ROM_INT(SDL_MOUSEBUTTONUP)},
    {MP_ROM_QSTR(MP_QSTR_BUTTON), MP_ROM_INT(3)},
    {MP_ROM_QSTR(MP_QSTR_SDL_BUTTON_LEFT), MP_ROM_INT(SDL_BUTTON_LEFT)},
    {MP_ROM_QSTR(MP_QSTR_SDL_BUTTON_MIDDLE), MP_ROM_INT(SDL_BUTTON_MIDDLE)},
    {MP_ROM_QSTR(MP_QSTR_SDL_BUTTON_RIGHT), MP_ROM_INT(SDL_BUTTON_RIGHT)},

    // SDL_MOUSEWHEEL: (TYPE, X, Y, DIRECTION, PRECISEX, PRECISEY, MOUSEX, MOUSEY)
    {MP_ROM_QSTR(MP_QSTR_SDL_MOUSEWHEEL), MP_ROM_INT(SDL_MOUSEWHEEL)},
    {MP_ROM_QSTR(MP_QSTR_SDL_MOUSEWHEEL_NORMAL), MP_ROM_INT(SDL_MOUSEWHEEL_NORMAL)},
    {MP_ROM_QSTR(MP_QSTR_SDL_MOUSEWHEEL_FLIPPED), MP_ROM_INT(SDL_MOUSEWHEEL_FLIPPED)},
    {MP_ROM_QSTR(MP_QSTR_DIRECTION), MP_ROM_INT(3)},
    {MP_ROM_QSTR(MP_QSTR_PRECISEX), MP_ROM_INT(4)},
    {MP_ROM_QSTR(MP_QSTR_PRECISEY), MP_ROM_INT(5)},
    {MP_ROM_QSTR(MP_QSTR_MOUSEX), MP_ROM_INT(6)},
    {MP_ROM_QSTR(MP_QSTR_MOUSEY), MP_ROM_INT(7)},

    // SDL_KEYDOWN, SDL_KEYUP: (TYPE, KEYNAME, MOD)
    {MP_ROM_QSTR(MP_QSTR_SDL_KEYDOWN), MP_ROM_INT(SDL_KEYDOWN)},
    {MP_ROM_QSTR(MP_QSTR_SDL_KEYUP), MP_ROM_INT(SDL_KEYUP)},
    {MP_ROM_QSTR(MP_QSTR_TYPE), MP_ROM_INT(0)},
    {MP_ROM_QSTR(MP_QSTR_KEYNAME), MP_ROM_INT(1)},
    {MP_ROM_QSTR(MP_QSTR_MOD), MP_ROM_INT(2)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_NONE), MP_ROM_INT(KMOD_NONE)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_LSHIFT), MP_ROM_INT(KMOD_LSHIFT)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_RSHIFT), MP_ROM_INT(KMOD_RSHIFT)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_LCTRL), MP_ROM_INT(KMOD_LCTRL)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_RCTRL), MP_ROM_INT(KMOD_RCTRL)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_LALT), MP_ROM_INT(KMOD_LALT)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_RALT), MP_ROM_INT(KMOD_RALT)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_LGUI), MP_ROM_INT(KMOD_LGUI)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_RGUI), MP_ROM_INT(KMOD_RGUI)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_NUM), MP_ROM_INT(KMOD_NUM)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_CAPS), MP_ROM_INT(KMOD_CAPS)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_MODE), MP_ROM_INT(KMOD_MODE)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_CTRL), MP_ROM_INT(KMOD_CTRL)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_LCTRL), MP_ROM_INT(KMOD_LCTRL)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_RCTRL), MP_ROM_INT(KMOD_RCTRL)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_SHIFT), MP_ROM_INT(KMOD_SHIFT)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_LSHIFT), MP_ROM_INT(KMOD_LSHIFT)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_RSHIFT), MP_ROM_INT(KMOD_RSHIFT)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_ALT), MP_ROM_INT(KMOD_ALT)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_LALT), MP_ROM_INT(KMOD_LALT)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_RALT), MP_ROM_INT(KMOD_RALT)},
    {MP_ROM_QSTR(MP_QSTR_KMOD_GUI), MP_ROM_INT(KMOD_GUI)},

    // SDL_QUIT: (TYPE)
    {MP_ROM_QSTR(MP_QSTR_SDL_QUIT), MP_ROM_INT(SDL_QUIT)},

    {MP_ROM_QSTR(MP_QSTR_RGB), MP_ROM_INT(0)},
    {MP_ROM_QSTR(MP_QSTR_BGR), MP_ROM_INT(1)},

    {MP_ROM_QSTR(MP_QSTR_BLACK), MP_ROM_INT(BLACK)},
    {MP_ROM_QSTR(MP_QSTR_BLUE), MP_ROM_INT(BLUE)},
    {MP_ROM_QSTR(MP_QSTR_RED), MP_ROM_INT(RED)},
    {MP_ROM_QSTR(MP_QSTR_GREEN), MP_ROM_INT(GREEN)},
    {MP_ROM_QSTR(MP_QSTR_CYAN), MP_ROM_INT(CYAN)},
    {MP_ROM_QSTR(MP_QSTR_MAGENTA), MP_ROM_INT(MAGENTA)},
    {MP_ROM_QSTR(MP_QSTR_YELLOW), MP_ROM_INT(YELLOW)},
    {MP_ROM_QSTR(MP_QSTR_WHITE), MP_ROM_INT(WHITE)},
    {MP_ROM_QSTR(MP_QSTR_Pin), (mp_obj_t)&mp_sdl_pin_type},
    {MP_ROM_QSTR(MP_QSTR_TRANSPARENT), MP_ROM_INT(-1)},
    {MP_ROM_QSTR(MP_QSTR_WRAP), MP_ROM_INT(OPTIONS_WRAP)},
    {MP_ROM_QSTR(MP_QSTR_WRAP_H), MP_ROM_INT(OPTIONS_WRAP_H)},
    {MP_ROM_QSTR(MP_QSTR_WRAP_V), MP_ROM_INT(OPTIONS_WRAP_V)}
};

static MP_DEFINE_CONST_DICT(mp_module_s3lcd_globals, s3lcd_module_globals_table);

const mp_obj_module_t mp_module_s3lcd = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&mp_module_s3lcd_globals,
};

MP_REGISTER_MODULE(MP_QSTR_s3lcd, mp_module_s3lcd);

//
// Pin ioctl implementation
//

mp_uint_t sdl_pin_ioctl(mp_obj_t self_in, mp_uint_t request, mp_uint_t arg, int *errcode) {
    mp_sdl_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);

    switch (request) {
        case MP_PIN_READ: {
            // Check if mapped to a keyboard key
            if (self->key_bind != SDL_SCANCODE_UNKNOWN) {
                const Uint8 *state = SDL_GetKeyboardState(NULL);
                int down = state[self->key_bind] ? 1 : 0; // 1 if key is held down
                // If a pull-up is configured, default is 1 and press yields 0
                if (self->pull == 3) { // PULL_UP
                    return down ? 0 : 1;
                } else if (self->pull == 4) { // PULL_DOWN
                    return down ? 1 : 0;
                }
                // No pull configured: pressed -> 1
                return down ? 1 : 0;
            }

            // Check if mapped to a mouse button
            if (self->mouse_bind != 0) {
                Uint32 mouse_state = SDL_GetMouseState(NULL, NULL);
                int down = (mouse_state & SDL_BUTTON(self->mouse_bind)) ? 1 : 0;
                if (self->pull == 3) { // PULL_UP
                    return down ? 0 : 1;
                } else if (self->pull == 4) { // PULL_DOWN
                    return down ? 1 : 0;
                }
                return down ? 1 : 0;
            }

            // No binding: return default based on pull
            if (self->pull == 3) { // PULL_UP -> default high
                return 1;
            } else if (self->pull == 4) { // PULL_DOWN -> default low
                return 0;
            }
            return 0;
        }

        case MP_PIN_WRITE:
            return 0;

        default:
            *errcode = MP_EINVAL;
            return -1;
    }
}
