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

#include "py/obj.h"
#include "py/binary.h"
#include "py/objstr.h"
#include "py/objmodule.h"
#include "py/runtime.h"
#include "py/builtin.h"
#include "py/mperrno.h"
#include "extmod/virtpin.h" // Contains mp_pin_p_t definitions

#include "mpfile.h"
#include "extmod/vfs.h"
#if defined(_WIN32) && !defined(NO_QSTR)
#define NOGDI
#include <windows.h>
#endif
#include "s3lcd.h"
#include "s3lcd_devices.h"

#include "jpg/tjpgd565.h"

#include "png/pngle.h"
#include "pngenc/pngenc.h"

#define UNUSED(x) (void)(x)
#define SWAP_BYTES(val) (((val >> 8) | (val << 8)) & 0xFFFF)

// MP_PI is not always defined in MicroPython
#ifndef MP_PI
#define MP_PI MICROPY_FLOAT_CONST(3.14159265358979323846)
#endif
#define RADIANS (3.14159265358979323846f / 180.0f)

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


// Match the ESP32 port's checked 32-bit mp_obj_get_int() on wider hosts.
static mp_int_t drawing_int(mp_obj_t arg) {
    mp_int_t value = mp_obj_get_int(arg);
    #if INTPTR_MAX > INT32_MAX
    if (value < INT32_MIN || value > INT32_MAX) {
        mp_raise_msg(&mp_type_OverflowError, MP_ERROR_TEXT("drawing argument outside signed 32-bit range"));
    }
    #endif
    return value;
}

static void set_pixel(s3lcd_obj_t *self, uint16_t x, uint16_t y, uint16_t color, uint8_t alpha) {
    if ((x < self->width) && (y < self->height)) {
        uint16_t *b = self->frame_buffer + y * self->width + x;
        if (alpha < 255) {
            color = alpha_blend_565(color, *b, alpha);
        }
        *b = color;
    }
}

static void fill_pixels(s3lcd_obj_t *self, uint16_t color) {
    uint16_t *b = self->frame_buffer;
    for (size_t i = 0; i < self->width * self->height; ++i) {
        *b++ = color;
    }
}

static void fill_rect_pixels(s3lcd_obj_t *self, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color, uint8_t alpha) {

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

#include "s3lcd_lines.h"

// Native modules built against the original driver use 16-bit coordinates.
void draw_pixel(s3lcd_obj_t *self, int16_t x, int16_t y, uint16_t color, uint8_t alpha) {
    plot_pixel(self, x, y, color, alpha);
}

void fast_hline(s3lcd_obj_t *self, int16_t x, int16_t y, int16_t w, uint16_t color, uint8_t alpha) {
    horizontal_line(self, x, y, w, color, alpha);
}

// Prefixed entry points accept the full internal coordinate range.
void s3lcd_draw_pixel(s3lcd_obj_t *self, int64_t x, int64_t y, uint16_t color, uint8_t alpha) {
    plot_pixel(self, x, y, color, alpha);
}

void s3lcd_fast_hline(s3lcd_obj_t *self, int64_t x, int64_t y, int64_t w, uint16_t color, uint8_t alpha) {
    horizontal_line(self, x, y, w, color, alpha);
}

static const s3lcd_device_t *resolve_device(mp_obj_t arg) {
    if (arg == mp_const_none) return NULL;
    const char *name;
    size_t length;
    if (arg == MP_OBJ_NULL) {
        name = SDL_getenv("S3LCD_DEVICE");
        if (!name || !*name) return NULL;
        length = strlen(name);
    } else {
        if (!mp_obj_is_str(arg)) mp_raise_TypeError(MP_ERROR_TEXT("device must be a string or None"));
        name = mp_obj_str_get_data(arg, &length);
    }
    for (size_t i = 0; i < MP_ARRAY_SIZE(s3lcd_device_registry); ++i) {
        const s3lcd_device_t *device = &s3lcd_device_registry[i];
        if (length == strlen(device->name) && !SDL_strncasecmp(name, device->name, length)) return device;
        for (const char *alias = device->aliases; *alias; alias += strlen(alias) + 1) {
            if (length == strlen(alias) && !SDL_strncasecmp(name, alias, length)) return device;
        }
    }
    mp_raise_ValueError(MP_ERROR_TEXT("unknown device, see s3lcd.devices()"));
}

// Listing the compiled registry requires neither a window nor filesystem access.
static mp_obj_t s3lcd_devices(void) {
    mp_obj_t ids[MP_ARRAY_SIZE(s3lcd_device_registry)];
    for (size_t i = 0; i < MP_ARRAY_SIZE(ids); ++i) {
        ids[i] = mp_obj_new_str_from_cstr(s3lcd_device_registry[i].name);
    }
    return mp_obj_new_tuple(MP_ARRAY_SIZE(ids), ids);
}
static MP_DEFINE_CONST_FUN_OBJ_0(s3lcd_devices_obj, s3lcd_devices);

// Keep board-specific configuration separate from device_info's public tuple.
static mp_obj_t s3lcd_device_config(size_t n_args, const mp_obj_t *args) {
    const s3lcd_device_t *device = resolve_device(n_args ? args[0] : MP_OBJ_NULL);
    if (!device) return mp_const_none;
    mp_obj_t fields[] = {
        device->board ? mp_obj_new_str_from_cstr(device->board) : mp_const_none,
        mp_obj_new_int(device->wide_rotation)
    };
    return mp_obj_new_tuple(MP_ARRAY_SIZE(fields), fields);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_device_config_obj, 0, 1, s3lcd_device_config);

#define DEVICE_MIN_SCALE 0.1
#define DEVICE_MAX_SCALE 16.0
#define DEVICE_SCALE_STEP 0.25

// Window coordinates must correspond to monitor pixels. SDL2 on Windows
// reports UI scaling, so query the monitor's raw density there instead.
static double monitor_dpi(int display) {
    #ifdef _WIN32
    SDL_Rect bounds;
    if (SDL_GetDisplayBounds(display, &bounds) == 0) {
        POINT center = {bounds.x + bounds.w / 2, bounds.y + bounds.h / 2};
        HMONITOR monitor = MonitorFromPoint(center, MONITOR_DEFAULTTONULL);
        HMODULE library = LoadLibraryExW(L"shcore.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (library) {
            typedef HRESULT (WINAPI *get_monitor_dpi_t)(HMONITOR, int, UINT *, UINT *);
            get_monitor_dpi_t query = (get_monitor_dpi_t)(void *)GetProcAddress(library, "GetDpiForMonitor");
            UINT x = 0, y = 0;
            // MDT_RAW_DPI = 2, available from Windows 8.1.
            bool ok = monitor && query && SUCCEEDED(query(monitor, 2, &x, &y));
            FreeLibrary(library);
            if (ok && x && y) return (x + (double)y) / 2;
        }
    }
    #else
    float dpi = 0;
    if (SDL_GetDisplayDPI(display, &dpi, NULL, NULL) == 0 && dpi > 0 && dpi <= 10000) {
        return dpi;
    }
    #endif
    static bool warned = false;
    if (!warned) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
            "s3lcd: monitor DPI unavailable, using 96 DPI. Set S3LCD_DPI to calibrate.");
        warned = true;
    }
    return 96.0;
}

// Use one ratio for both axes so ruler rounding never stretches the panel.
static double device_unit_scale(const s3lcd_obj_t *self, int display) {
    const s3lcd_device_t *device = self->device;
    double dpi = self->dpi_override > 0 ? self->dpi_override : monitor_dpi(display);
    double mm = SDL_sqrt(device->width_mm * device->width_mm + device->height_mm * device->height_mm);
    double pixels = SDL_sqrt((double)device->lcd.w * device->lcd.w + (double)device->lcd.h * device->lcd.h);
    return dpi * mm / (25.4 * pixels);
}

static device_filter_t device_filter(const char *value) {
    if (!value || !*value || !SDL_strcasecmp(value, "auto")) return DEVICE_FILTER_AUTO;
    if (!SDL_strcasecmp(value, "nearest")) return DEVICE_FILTER_NEAREST;
    if (!SDL_strcasecmp(value, "linear")) return DEVICE_FILTER_LINEAR;
    if (!SDL_strcasecmp(value, "area")) return DEVICE_FILTER_AREA;
    mp_raise_ValueError(MP_ERROR_TEXT("filter must be auto, nearest, linear or area"));
}

static double device_startup_ratio(const s3lcd_obj_t *self, int display) {
    if (self->pixel_scale) {
        return (double)self->device->width / self->device->lcd.w;
    }
    return self->startup_scale * device_unit_scale(self, display);
}

static void device_size(const s3lcd_device_t *device, double scale, int display,
    int *width, int *height) {
    SDL_Rect bounds;
    if (SDL_GetDisplayUsableBounds(display, &bounds) == 0 && bounds.w > 0 && bounds.h > 0) {
        scale = MIN(scale, (double)bounds.w / device->scene_width);
        scale = MIN(scale, (double)bounds.h / device->scene_height);
    }
    *width = MAX(1, (int)(device->scene_width * scale + 0.5));
    *height = MAX(1, (int)(device->scene_height * scale + 0.5));
}

// Consume window shortcuts in every SDL event loop, including controls().
static bool device_shortcut(s3lcd_obj_t *self, const SDL_Event *event) {
    if (!self->device || !self->win || (event->type != SDL_KEYDOWN && event->type != SDL_KEYUP) ||
        event->key.windowID != SDL_GetWindowID(self->win)) return false;
    SDL_Keycode key = event->key.keysym.sym;
    bool fullscreen = (SDL_GetWindowFlags(self->win) & SDL_WINDOW_FULLSCREEN) != 0;
    if (key == SDLK_F11) {
        if (event->type == SDL_KEYDOWN && !event->key.repeat) {
            if (SDL_SetWindowFullscreen(self->win, fullscreen ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) < 0) {
                mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("SDL fullscreen: %s"), SDL_GetError());
            }
        }
        return true;
    }
    if (!(event->key.keysym.mod & KMOD_CTRL)) return false;
    int direction;
    switch (key) {
        case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS: direction = 1; break;
        case SDLK_MINUS: case SDLK_KP_MINUS: direction = -1; break;
        case SDLK_0: case SDLK_KP_0: direction = 0; break;
        default: return false;
    }
    if (event->type == SDL_KEYUP || event->key.repeat || fullscreen) return true;
    const s3lcd_device_t *device = self->device;
    int w, h;
    SDL_GetWindowSize(self->win, &w, &h);
    int display = SDL_GetWindowDisplayIndex(self->win);
    double ratio;
    if (direction) {
        double unit = device_unit_scale(self, display);
        double current = MIN((double)w / device->scene_width, (double)h / device->scene_height) / unit;
        double scale = current + direction * DEVICE_SCALE_STEP;
        ratio = MAX(DEVICE_MIN_SCALE, MIN(DEVICE_MAX_SCALE, scale)) * unit;
    } else {
        ratio = device_startup_ratio(self, display);
    }
    if (SDL_GetWindowFlags(self->win) & SDL_WINDOW_MAXIMIZED) SDL_RestoreWindow(self->win);
    device_size(device, ratio, display, &w, &h);
    SDL_SetWindowSize(self->win, w, h);
    return true;
}

static mp_obj_t s3lcd_device_info(size_t n_args, const mp_obj_t *args) {
    const s3lcd_device_t *device = resolve_device(n_args ? args[0] : MP_OBJ_NULL);
    if (!device) return mp_const_none;
    mp_obj_t fields[] = {mp_obj_new_str_from_cstr(device->name),
        mp_obj_new_int(device->width), mp_obj_new_int(device->height)};
    return mp_obj_new_tuple(MP_ARRAY_SIZE(fields), fields);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_device_info_obj, 0, 1, s3lcd_device_info);

#if MICROPY_PY_SYS_SETTRACE
// Keep only SDL handles here. Holding Python objects would prevent their
// finalizers from closing windows when the application drops a display.
typedef struct debug_window {
    SDL_Window *window;
    SDL_Texture *presented;
    const s3lcd_device_t *device;
    SDL_Texture *background;
    device_view_t *view;
    struct debug_window *next;
} debug_window_t;

static debug_window_t *debug_windows;
static bool debug_display_enabled;

static debug_window_t **debug_window_slot(SDL_Window *window) {
    debug_window_t **slot = &debug_windows;
    while (*slot && (*slot)->window != window) slot = &(*slot)->next;
    return slot;
}

static mp_obj_t s3lcd_debug_pump(void) {
    // The runner calls once before starting the script to enable tracking.
    debug_display_enabled = true;
    if (debug_windows) {
        // Pump the OS queue without consuming the application's SDL events.
        SDL_PumpEvents();
        for (debug_window_t *entry = debug_windows; entry; entry = entry->next) {
            if (!entry->presented || (SDL_GetWindowFlags(entry->window) &
                (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED))) continue;
            SDL_Renderer *renderer = SDL_GetRenderer(entry->window);
            if (renderer && draw_window(renderer, entry->presented, entry->device, entry->background, entry->view) == 0) {
                SDL_RenderPresent(renderer);
            }
        }
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_0(s3lcd_debug_pump_obj, s3lcd_debug_pump);
#endif

// Construction allocates the framebuffer. init() opens the SDL window
// for presentation and input. See sphinx/s3lcd.rst for constructor forms.
static void release_window(s3lcd_obj_t *self) {
    #if MICROPY_PY_SYS_SETTRACE
    if (debug_windows) {
        debug_window_t **slot = debug_window_slot(self->win);
        if (*slot) {
            debug_window_t *entry = *slot;
            *slot = entry->next;
            SDL_free(entry);
        }
    }
    #endif
    if (self->pad) SDL_GameControllerClose(self->pad);
    if (self->input) SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
    if (self->view) {
        for (int i = 0; i < 2; ++i) {
            if (self->view->halves[i]) SDL_DestroyTexture(self->view->halves[i]);
        }
        if (self->view->reduced) SDL_DestroyTexture(self->view->reduced);
        SDL_free(self->view);
        self->view = NULL;
    }
    if (self->background) SDL_DestroyTexture(self->background);
    self->background = NULL;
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
    #if defined(_WIN32) && defined(SDL_HINT_WINDOWS_DPI_AWARENESS)
    if (self->device && !SDL_WasInit(SDL_INIT_VIDEO)) {
        SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    }
    #endif
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("SDL video: %s"), SDL_GetError());
    }
    self->dma_buffer_count = MAX(self->width, self->height) > self->dma_rows ? 2 : 1;
    self->idle_mode = false;
    self->closed = false;
    self->last_show_ms = SDL_GetTicks();
    self->auto_poll_events = true;
    int window_w = self->width * self->x_scale, window_h = self->height * self->y_scale;
    if (self->device) {
        device_size(self->device, device_startup_ratio(self, 0), 0, &window_w, &window_h);
        self->window_flags |= SDL_WINDOW_RESIZABLE;
    }
    self->win = SDL_CreateWindow(self->title, self->x, self->y, window_w, window_h, self->window_flags);
    if (self->win) self->renderer = SDL_CreateRenderer(self->win, -1, self->render_flags);
    if (self->renderer) {
        self->texture = SDL_CreateTexture(self->renderer, SDL_PIXELFORMAT_RGB565,
            SDL_TEXTUREACCESS_STREAMING, self->width, self->height);
    }
    if (self->texture && self->device) {
        bool snapshot = self->device->gap_px || self->filter == DEVICE_FILTER_AUTO ||
            self->filter == DEVICE_FILTER_AREA;
        size_t bytes = snapshot ? (size_t)self->width * self->height * sizeof(uint16_t) : 0;
        self->view = SDL_calloc(1, sizeof(device_view_t) + bytes);
        if (self->view) {
            self->view->filter = self->filter;
            self->background = load_background(self->renderer, self->device);
            if (self->background) SDL_SetTextureScaleMode(self->background, SDL_ScaleModeLinear);
        } else {
            SDL_OutOfMemory();
        }
    }
    if (!self->texture || (self->device && !self->background)) {
        char reason[256];
        SDL_strlcpy(reason, SDL_GetError(), sizeof(reason));
        release_window(self);
        mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("SDL window: %s"), reason);
    }
    #if MICROPY_PY_SYS_SETTRACE
    if (debug_display_enabled) {
        debug_window_t *entry = SDL_calloc(1, sizeof(*entry));
        if (!entry) {
            release_window(self);
            mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("debug display"));
        }
        entry->window = self->win;
        entry->device = self->device;
        entry->background = self->background;
        entry->view = self->view;
        entry->next = debug_windows;
        debug_windows = entry;
    }
    #endif
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_init_obj, s3lcd_init);

static void require_dma_idle(s3lcd_obj_t *self) {
    if (self->pipeline_active) {
        mp_raise_OSError(MP_EBUSY);
    }
}

static void require_command_io(s3lcd_obj_t *self) {
    require_dma_idle(self);
    if (self->rgb_bus) {
        mp_raise_msg(&mp_type_NotImplementedError, MP_ERROR_TEXT("LCD command bus unavailable"));
    }
}

static mp_obj_t s3lcd_inversion_mode(mp_obj_t obj, mp_obj_t value) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(obj);
    require_dma_idle(self);
    self->inversion_mode = mp_obj_is_true(value);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(s3lcd_inversion_mode_obj, s3lcd_inversion_mode);

static mp_obj_t s3lcd_idle_mode(mp_obj_t obj, mp_obj_t value) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(obj);
    require_command_io(self);
    if (!self->win) {
        mp_raise_msg(&mp_type_NotImplementedError, MP_ERROR_TEXT("LCD command bus unavailable"));
    }
    self->idle_mode = mp_obj_is_true(value);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(s3lcd_idle_mode_obj, s3lcd_idle_mode);

// SDL presents synchronously. Only emulate the staging count and busy state.
static mp_obj_t s3lcd_dma_buffers(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    if (self->rgb_bus) {
        mp_raise_msg(&mp_type_NotImplementedError, MP_ERROR_TEXT("requires SPI or I80"));
    }
    if (!self->win) {
        mp_raise_OSError(MP_ENODEV);
    }
    if (n_args == 2) {
        require_dma_idle(self);
        mp_int_t count = mp_obj_get_int(args[1]);
        if (count != 1 && count != 2) {
            mp_raise_ValueError(MP_ERROR_TEXT("expected one or two DMA buffers"));
        }
        self->dma_buffer_count = count;
    }
    return MP_OBJ_NEW_SMALL_INT(self->dma_buffer_count);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_dma_buffers_obj, 1, 2, s3lcd_dma_buffers);

/// #### .reset()
/// Reset the display.

static mp_obj_t s3lcd_reset(mp_obj_t self_in) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(self_in);
    require_command_io(self);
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
    mp_int_t x = drawing_int(args[1]);
    mp_int_t y = drawing_int(args[2]);
    mp_int_t w = drawing_int(args[3]);
    mp_int_t h = drawing_int(args[4]);
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(6, mp_int_t, mp_obj_get_int, alpha, 255)

    // Clip before narrowing to the framebuffer's unsigned coordinates.
    if (w <= 0 || h <= 0 || x >= self->width || y >= self->height || x <= -w || y <= -h) {
        return mp_const_none;
    }
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    fill_rect_pixels(self, x, y, MIN(w, self->width - x), MIN(h, self->height - y), color, alpha);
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
    memset(self->frame_buffer, color & 0xff , self->frame_buffer_size_bytes);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_clear_obj, 1, 2, s3lcd_clear);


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
        fill_pixels(self, color);
    } else if (alpha) {
        fill_rect_pixels(self, 0, 0, self->width, self->height, color, alpha);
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
    mp_int_t x = drawing_int(args[1]);
    mp_int_t y = drawing_int(args[2]);
    OPTIONAL_ARG(3, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, alpha, 255)

    plot_pixel(self, x, y, color, alpha);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_pixel_obj, 3, 5, s3lcd_pixel);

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
    mp_int_t x0 = drawing_int(args[1]);
    mp_int_t y0 = drawing_int(args[2]);
    mp_int_t x1 = drawing_int(args[3]);
    mp_int_t y1 = drawing_int(args[4]);
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(6, mp_int_t, mp_obj_get_int, alpha, 255)

    line(self, x0, y0, x1, y1, color, alpha);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_line_obj, 5, 7, s3lcd_line);

// Keep decoded JPEG blocks and ordinary non-overlapping blits on the fast path.
static void blit_pixels(uint16_t *fb, int stride, const uint8_t *src, int width,
    const pixel_clip_t *c, uint8_t alpha) {
    const uint8_t *first = src + 2 * ((size_t)c->sy * width + c->sx);
    uint16_t *dst = fb + c->y * stride + c->x;
    size_t rows = c->h - 1;
    uintptr_t d = (uintptr_t)dst, s = (uintptr_t)first;
    if (d >= s ? d - s >= 2 * (rows * width + c->w) : s - d >= 2 * (rows * stride + c->w)) {
        copy_pixels(fb, stride, src, width, c, alpha);
        return;
    }

    if (width == stride) {
        // Equal strides give every pixel the same displacement.
        for (int i = 0; i < c->h; ++i) {
            int row = (d > s ? c->h - 1 - i : i) * stride;
            const uint8_t *line = first + 2 * row;
            if (alpha == 255) {
                memmove(dst + row, line, 2 * c->w);
            } else {
                for (int j = 0; j < c->w; ++j) {
                    int x = d > s ? c->w - 1 - j : j;
                    uint16_t color;
                    memcpy(&color, line + 2 * x, sizeof(color));
                    dst[row + x] = alpha_blend_565(color, dst[row + x], alpha);
                }
            }
        }
        return;
    }

    // Different strides can require both directions. Snapshot only visible pixels.
    size_t bytes = (size_t)c->w * c->h * 2;
    uint8_t *snapshot = m_malloc(bytes);
    for (int i = 0; i < c->h; ++i) {
        memcpy(snapshot + 2 * i * c->w, first + 2 * (size_t)i * width, 2 * c->w);
    }
    pixel_clip_t packed = *c;
    packed.sx = packed.sy = 0;
    copy_pixels(fb, stride, snapshot, c->w, &packed, alpha);
    m_del(uint8_t, snapshot, bytes);
}

// Reject offscreen origins before converting desktop integers to pixel offsets.
static bool clip_image(pixel_clip_t *c, s3lcd_obj_t *self, mp_int_t x, mp_int_t y,
    int width, int height) {
    return x < self->width && y < self->height && x > -width && y > -height &&
        clip_pixels(c, self->width, self->height, x, y, width, height);
}

static void blit_rgb565(s3lcd_obj_t *self, const mp_buffer_info_t *buf, mp_int_t x, mp_int_t y,
    mp_int_t width, mp_int_t height, uint8_t alpha) {
    if (width <= 0 || height <= 0 || width > INT_MAX || height > INT_MAX ||
        (size_t)width > buf->len / 2 / height) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid dimensions or short RGB565 buffer"));
    }
    pixel_clip_t c;
    if (alpha && clip_image(&c, self, x, y, width, height)) {
        MARK_DIRTY(self, c.x, c.y, c.w, c.h);
        blit_pixels(self->frame_buffer, self->width, buf->buf, width, &c, alpha);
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
    mp_int_t x = drawing_int(args[2]);
    mp_int_t y = drawing_int(args[3]);
    mp_int_t w = drawing_int(args[4]);
    mp_int_t h = drawing_int(args[5]);
    OPTIONAL_ARG(6, mp_int_t, mp_obj_get_int, alpha, 255)

    blit_rgb565(self, &buf_info, x, y, w, h, alpha);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_blit_buffer_obj, 6, 7, s3lcd_blit_buffer);

#include "s3lcd_fonts.h"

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
    char single[2];
    const char *text = vector_text(args[2], single);
    mp_int_t x = drawing_int(args[3]);
    mp_int_t y = drawing_int(args[4]);
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(6, float, vector_scale, scale, 1)
    OPTIONAL_ARG(7, mp_int_t, mp_obj_get_int, alpha, 255)

    hershey_font_t font;
    load_hershey_font(&font, args[1]);
    // Only round when placing a glyph so fractional advances do not drift.
    float advance = 0;
    unsigned char c;
    while ((c = *text++)) {
        if (c < 32 || c > 127) continue;
        const uint8_t *glyph = hershey_glyph(&font, c);
        int64_t pos_x = (int64_t)x + (int32_t)vector_advance(advance, scale);
        draw_vector_glyph(self, glyph, pos_x, y, color, scale, alpha);
        advance += glyph[2] - glyph[1];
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
    char single[2];
    const char *s = vector_text(args[2], single);
    OPTIONAL_ARG(3, float, vector_scale, scale, 1)
    hershey_font_t font;
    load_hershey_font(&font, args[1]);

    float print_width = 0;
    unsigned char c;
    while ((c = *s++)) {
        if (c >= 32 && c <= 127) {
            const uint8_t *glyph = hershey_glyph(&font, c);
            print_width += glyph[2] - glyph[1];
        }
    }
    return mp_obj_new_int_from_float(vector_advance(print_width, scale));
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_draw_len_obj, 3, 4, s3lcd_draw_len);

static void draw_glyph(s3lcd_obj_t *self, mp_int_t x, mp_int_t y, int width, int height,
    const uint8_t *data, size_t offset, int bpp, int fg, int bg, uint8_t alpha) {
    pixel_clip_t c;
    if (alpha && clip_image(&c, self, x, y, width, height)) {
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
        unichar ch = utf8_get_char(s);
        s = utf8_next_char(s);

        size_t char_index = font_map_index(map_data, map_len, ch);
        if (char_index == SIZE_MAX) continue;
        if (char_index >= widths_bufinfo.len) {
            mp_raise_ValueError(MP_ERROR_TEXT("short font widths"));
        }
        print_width += widths_data[char_index];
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

    mp_int_t x = drawing_int(args[3]);
    mp_int_t y = drawing_int(args[4]);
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
        unichar ch = utf8_get_char(s);
        s = utf8_next_char(s);

        size_t char_index = font_map_index(map_data, map_len, ch);
        if (char_index == SIZE_MAX) continue;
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

    mp_int_t x = drawing_int(args[2]);
    mp_int_t y = drawing_int(args[3]);

    mp_buffer_info_t bufinfo;
    mp_get_buffer_raise(bitmap_tuple[0], &bufinfo, MP_BUFFER_READ);

    mp_int_t width = drawing_int(bitmap_tuple[1]);
    mp_int_t height = drawing_int(bitmap_tuple[2]);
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
    mp_int_t x = drawing_int(args[2]);
    mp_int_t y = drawing_int(args[3]);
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
    if (width <= 0 || height <= 0 || width > INT_MAX || height > INT_MAX || bpp < 1 || bpp > 8 ||
        (size_t)width > (SIZE_MAX - 7) / height / bpp / ((size_t)idx + 1)) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid bitmap dimensions"));
    }
    size_t bits = (size_t)width * height * bpp;
    if ((bits * (idx + 1u) + 7) / 8 > bufinfo.len) {
        mp_raise_ValueError(MP_ERROR_TEXT("short bitmap data"));
    }

    pixel_clip_t c;
    if (alpha && clip_image(&c, self, x, y, width, height)) {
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
                dst[i] = alpha_blend_565(SWAP_BYTES(color), dst[i], alpha);
            }
        }
    }
    return mp_const_none;
}

static mp_obj_t s3lcd_bitmap(size_t n_args, const mp_obj_t *args) {

    if (mp_obj_is_type(args[1], &mp_type_tuple)) {
        mp_arg_check_num(n_args, 0, 4, 5, false);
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

    mp_int_t x0 = drawing_int(args[3]);
    mp_int_t y0 = drawing_int(args[4]);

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
static void apply_rotation(s3lcd_obj_t *self, mp_int_t index) {
    int r = index % self->rotation_count;
    if (r < 0) r += self->rotation_count;
    int width = self->rotations[r].width, height = self->rotations[r].height;
    if (self->device && (width != self->device->width || height != self->device->height)) {
        mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("%s requires %dx%d logical pixels"),
            self->device->name, self->device->width, self->device->height);
    }
    if (width * self->x_scale > 8192 || height * self->y_scale > 8192) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid rotated display size"));
    }
    if (width != self->width || height != self->height) {
        if (self->win) {
            SDL_Texture *next = SDL_CreateTexture(self->renderer, SDL_PIXELFORMAT_RGB565,
                SDL_TEXTUREACCESS_STREAMING, width, height);
            if (!next) {
                mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("rotation: %s"), SDL_GetError());
            }
            #if MICROPY_PY_SYS_SETTRACE
            debug_window_t *entry = *debug_window_slot(self->win);
            if (entry) entry->presented = NULL;
            #endif
            SDL_DestroyTexture(self->texture);
            self->texture = next;
            SDL_SetWindowSize(self->win, width * self->x_scale, height * self->y_scale);
        }
        self->width = width;
        self->height = height;
    }
    self->rotation = r;
    self->top = self->offset = 0;
    self->rows = self->height;
}

static mp_obj_t s3lcd_rotation(mp_obj_t obj, mp_obj_t value) {
    require_dma_idle(MP_OBJ_TO_PTR(obj));
    // Like the board driver, only the constructor indexes the full table.
    apply_rotation(MP_OBJ_TO_PTR(obj), mp_obj_get_int(value) & 3);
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

static mp_obj_t s3lcd_show(size_t n_args, const mp_obj_t *args);

static mp_obj_t scroll_impl(size_t n_args, const mp_obj_t *args, bool present) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_int_t xstep = drawing_int(args[1]);
    mp_int_t ystep = drawing_int(args[2]);
    OPTIONAL_ARG(3, mp_int_t, mp_obj_get_int, fill, 0)

    if (present) {
        s3lcd_show(1, args);
    }
    // Beyond one screen the entire destination is exposed.
    xstep = MAX(-self->width, MIN(xstep, self->width));
    ystep = MAX(-self->height, MIN(ystep, self->height));
    if (scroll_pixels(self->frame_buffer, self->width, self->height, xstep, ystep, n_args > 3, fill)) {
        MARK_DIRTY(self, 0, 0, self->width, self->height);
    }
    return mp_const_none;
}

static mp_obj_t s3lcd_scroll(size_t n_args, const mp_obj_t *args) {
    return scroll_impl(n_args, args, false);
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
    mp_int_t x = drawing_int(args[1]);
    mp_int_t y = drawing_int(args[2]);
    mp_int_t w = drawing_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)

    horizontal_line(self, x, y, w, color, alpha);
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
    mp_int_t x = drawing_int(args[1]);
    mp_int_t y = drawing_int(args[2]);
    mp_int_t w = drawing_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)

    vertical_line(self, x, y, w, color, alpha);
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
    mp_int_t xm = drawing_int(args[1]);
    mp_int_t ym = drawing_int(args[2]);
    mp_int_t r = drawing_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)

    if (r < 0) {
        return mp_const_none;
    }
    plot_pixel(self, xm, ym + r, color, alpha);
    if (r == 0) {
        return mp_const_none;
    }
    plot_pixel(self, xm, ym - r, color, alpha);
    plot_pixel(self, xm + r, ym, color, alpha);
    plot_pixel(self, xm - r, ym, color, alpha);

    mp_int_t f = 1 - r;
    mp_int_t y = r;
    for (mp_int_t x = 1; x <= y; ++x) {
        if (f >= 0) {
            --y;
            f -= 2 * y;
        }
        if (x > y) {
            break;
        }
        f += 2 * x + 1;
        plot_pixel(self, xm + x, ym + y, color, alpha);
        plot_pixel(self, xm - x, ym + y, color, alpha);
        plot_pixel(self, xm + x, ym - y, color, alpha);
        plot_pixel(self, xm - x, ym - y, color, alpha);
        if (x == y) {
            break;
        }
        plot_pixel(self, xm + y, ym + x, color, alpha);
        plot_pixel(self, xm - y, ym + x, color, alpha);
        plot_pixel(self, xm + y, ym - x, color, alpha);
        plot_pixel(self, xm - y, ym - x, color, alpha);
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
    mp_int_t xm = drawing_int(args[1]);
    mp_int_t ym = drawing_int(args[2]);
    mp_int_t r = drawing_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)

    if (r < 0) {
        return mp_const_none;
    }
    mp_int_t f = 1 - r;
    mp_int_t y = r;
    for (mp_int_t x = 0; x <= y; ++x) {
        vertical_line(self, xm + x, ym - y, 2 * y + 1, color, alpha);
        if (x != 0) {
            vertical_line(self, xm - x, ym - y, 2 * y + 1, color, alpha);
        }
        if (x == y) {
            break;
        }
        // Emit the outer columns only when their final height is known.
        if (f >= 0) {
            vertical_line(self, xm + y, ym - x, 2 * x + 1, color, alpha);
            vertical_line(self, xm - y, ym - x, 2 * x + 1, color, alpha);
            --y;
            f -= 2 * y;
        }
        f += 2 * x + 3;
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
    int32_t x = drawing_int(args[1]);
    int32_t y = drawing_int(args[2]);
    int32_t w = drawing_int(args[3]);
    int32_t h = drawing_int(args[4]);
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(6, mp_int_t, mp_obj_get_int, alpha, 255)

    if (w <= 0 || h <= 0) {
        return mp_const_none;
    }
    // A wrapped origin can be reduced before computing the opposite edge.
    if (self->options & OPTIONS_WRAP_H) x = mod(x, self->width);
    if (self->options & OPTIONS_WRAP_V) y = mod(y, self->height);
    if (x >= self->width || y >= self->height || x <= -w || y <= -h) {
        return mp_const_none;
    }
    if (w == 1) {
        vertical_line(self, x, y, h, color, alpha);
        return mp_const_none;
    }
    horizontal_line(self, x, y, w, color, alpha);
    if (h > 1) {
        int64_t bottom = (int64_t)y + h - 1;
        horizontal_line(self, x, bottom, w, color, alpha);
    }
    if (h > 2) {
        int64_t right = (int64_t)x + w - 1;
        vertical_line(self, x, y + 1, h - 2, color, alpha);
        vertical_line(self, right, y + 1, h - 2, color, alpha);
    }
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
/// The module form also accepts a leading display argument.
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
    mp_int_t width = drawing_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, bg_color, BLACK)

    if (width > INT_MAX || !bitarray_fits(bitarray_info.len, width, buffer_info.len)) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid width or short RGB565 output buffer"));
    }
    map_bitarray_to_rgb565(bitarray_info.buf, buffer_info.buf, bitarray_info.len, width, color, bg_color);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_map_bitarray_to_rgb565_obj, 4, 6, s3lcd_map_bitarray_to_rgb565);

//
// jpg routines
//

// Per-call state. The NLR callback receives the address of the first member.
typedef struct {
    nlr_jump_callback_node_t cleanup;
    void *pool;
    mp_file_t *fp;                      // File pointer for input function
    uint8_t *frame_buffer;              // Pointer to the frame buffer for output function
    int dst_x, dst_y;                  // Visible image origin, possibly negative
    uint16_t left;                      // jpg crop left column
    uint16_t top;                       // jpg crop top row
    uint16_t right;                     // jpg crop right column
    uint16_t bottom;                    // jpg crop bottom row

    s3lcd_obj_t *self;                  // display object

    uint8_t *data;                      // Pointer to the input data
    uint32_t data_index;                // Index of the input data
    uint32_t data_length;               // Length of the input data

} jpeg_device_t;

//
// buffer input function
//

static unsigned int buffer_in_func(     // Returns number of bytes read (zero on error)
    JDEC *jd,                           // Decompression object
    uint8_t *buff,                      // Pointer to the read buffer (null to remove data)
    unsigned int nbyte) {               // Number of bytes to read/remove
    jpeg_device_t *dev = (jpeg_device_t *)jd->device;

    if (dev->data_index + nbyte > dev->data_length) {
        nbyte = dev->data_length - dev->data_index;
    }

    if (buff && nbyte) {
        memcpy(buff, (uint8_t *)(dev->data + dev->data_index), nbyte);
    }

    dev->data_index += nbyte;
    return nbyte;
}


//
// file input function
//

static unsigned int file_in_func(           // Returns number of bytes read (zero on error)
    JDEC *jd,                               // Decompression object
    uint8_t *buff,                          // Pointer to the read buffer (null to remove data)
    unsigned int nbyte) {                   // Number of bytes to read/remove
    jpeg_device_t *dev = (jpeg_device_t *)jd->device;       // Device identifier for the session (5th argument of jd_prepare function)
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
    jpeg_device_t *dev = (jpeg_device_t *)jd->device;
    if (!dev->frame_buffer) {
        return 1;  // Decode offscreen images normally, including error reporting.
    }
    int width = rect->right - rect->left + 1;
    int height = rect->bottom - rect->top + 1;
    pixel_clip_t clip;
    if (clip_pixels(&clip, dev->self->width, dev->self->height,
        dev->dst_x + rect->left, dev->dst_y + rect->top, width, height)) {
        // A decoded block can be wider than the display. Keep its source stride.
        copy_pixels((uint16_t *)dev->frame_buffer, dev->self->width, bitmap, width, &clip, 255);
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
    jpeg_device_t *dev = (jpeg_device_t *)jd->device;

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
                (uint16_t *)dev->frame_buffer + ((row - dev->top) * dev_width) + left - dev->left,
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
    jpeg_device_t *dev = context;
    if (dev->pool) {
        m_del(uint8_t, dev->pool, JPEG_POOL_SIZE);
    }
    if (!dev->self && dev->frame_buffer) {
        // Only jpg_decode allocates an output buffer. The display owns its framebuffer.
        m_del(uint8_t, dev->frame_buffer, 2 * (size_t)(dev->right - dev->left + 1) * (dev->bottom - dev->top + 1));
    }
    if (dev->fp) {
        mp_close(dev->fp);
    }
}

// A NULL display requests a new RGB565 bytearray instead of direct drawing.
static mp_obj_t jpeg_process(s3lcd_obj_t *display, mp_obj_t source, mp_int_t x, mp_int_t y,
    mp_int_t width, mp_int_t height, bool detailed) {
    jpeg_device_t dev = {.self = display};
    JDEC decoder = {0};
    const size_t pool_size = JPEG_POOL_SIZE;
    nlr_push_jump_callback(&dev.cleanup, jpeg_cleanup);
    dev.pool = m_malloc(pool_size);
    if (mp_obj_is_type(source, &mp_type_bytes)) {
        mp_buffer_info_t buf;
        mp_get_buffer_raise(source, &buf, MP_BUFFER_READ);
        dev.data = buf.buf;
        dev.data_length = buf.len;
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
        // Check full-width coordinates before narrowing. Intersecting origins
        // are bounded by the 16-bit image and display dimensions.
        if (x > -(mp_int_t)decoder.width && x < display->width &&
            y > -(mp_int_t)decoder.height && y < display->height) {
            dev.dst_x = x;
            dev.dst_y = y;
            dev.frame_buffer = (uint8_t *)display->frame_buffer;
            MARK_DIRTY(display, dev.dst_x, dev.dst_y, decoder.width, decoder.height);
        }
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
        dev.frame_buffer = m_malloc0(size);
    }

    result = jd_decomp(&decoder, display ? jpg_out : out_crop, 0);
    if (result != JDR_OK) {
        nlr_pop_jump_callback(true);
        raise_jpeg_error(detailed, false, result);
    }

    mp_obj_t output = mp_const_none;
    if (!display) {
        mp_obj_t items[] = {
            mp_obj_new_bytearray_by_ref(size, dev.frame_buffer), mp_obj_new_int(width), mp_obj_new_int(height)
        };
        output = mp_obj_new_tuple(3, items);
        dev.frame_buffer = NULL;  // The returned bytearray now owns the GC allocation.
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
    return jpeg_process(self, args[1], drawing_int(args[2]), drawing_int(args[3]),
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
    return jpeg_process(NULL, args[1], drawing_int(args[2]), drawing_int(args[3]),
        drawing_int(args[4]), drawing_int(args[5]), detailed);
}
static MP_DEFINE_CONST_FUN_OBJ_KW(s3lcd_jpg_decode_obj, 2, s3lcd_jpg_decode);


//
// PNG Routines using the pngle library from https://github.com/kikuchan/pngle
// licensed under the MIT License
//

typedef struct {
    nlr_jump_callback_node_t cleanup;
    s3lcd_obj_t *self;
    pngle_t *decoder;
    FILE *file;
    mp_int_t top, left;
    uint64_t pixels;
    bool done;
} png_user_data_t;

static void png_cleanup(void *context) {
    png_user_data_t *data = context;
    if (data->file) {
        fclose(data->file);
    }
    pngle_destroy(data->decoder);
}

static void png_done(pngle_t *decoder) {
    png_user_data_t *data = pngle_get_user_data(decoder);
    data->done = true;
}

void s3lcd_png_on_draw(pngle_t *pngle, uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint8_t rgba[4]) {
    png_user_data_t *user_data = pngle_get_user_data(pngle);
    s3lcd_obj_t *self = user_data->self;
    // Adam7 preview rectangles overlap. Composite each actual sample once.
    (void)w;
    (void)h;
    user_data->pixels++;
    if (user_data->left >= self->width || user_data->top >= self->height) {
        return;
    }
    int64_t px = (int64_t)x + user_data->left;
    int64_t py = (int64_t)y + user_data->top;
    if (px >= 0 && px < self->width && py >= 0 && py < self->height) {
        set_pixel(self, px, py, color565(rgba[0], rgba[1], rgba[2]), rgba[3]);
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
    require_dma_idle(self);

    mp_int_t x = drawing_int(args[2]);
    mp_int_t y = drawing_int(args[3]);

    png_user_data_t data = {.self = self, .top = y, .left = x, .decoder = pngle_new(self)};
    if (!data.decoder) {
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("cannot allocate PNG decoder"));
    }
    nlr_push_jump_callback(&data.cleanup, png_cleanup);
    pngle_set_user_data(data.decoder, &data);
    pngle_set_draw_callback(data.decoder, s3lcd_png_on_draw);
    pngle_set_done_callback(data.decoder, png_done);

    if (mp_obj_is_type(args[1], &mp_type_bytes)) {
        mp_buffer_info_t bufinfo;
        mp_get_buffer_raise(args[1], &bufinfo, MP_BUFFER_READ);
        if (pngle_feed(data.decoder, bufinfo.buf, bufinfo.len) < 0) {
            mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("png decompress failed: %s"), pngle_error(data.decoder));
        }
    } else {
        const char *filename = mp_obj_str_get_str(args[1]);
        data.file = fopen(filename, "rb");
        if (!data.file) {
            mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("cannot open file: %s"), filename);
        }
        char buf[PNG_BUFFER_SIZE];
        size_t len, remain = 0;
        while ((len = fread(buf + remain, 1, sizeof(buf) - remain, data.file)) > 0) {
            int fed = pngle_feed(data.decoder, buf, remain + len);
            if (fed < 0) {
                mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("png decompress failed: %s"), pngle_error(data.decoder));
            }
            remain = remain + len - fed;
            if (remain) {
                memmove(buf, buf + fed, remain);
            }
        }
        if (ferror(data.file)) {
            mp_raise_msg(&mp_type_OSError, MP_ERROR_TEXT("PNG read failed"));
        }
    }
    uint64_t expected = (uint64_t)pngle_get_width(data.decoder) * pngle_get_height(data.decoder);
    if (!data.done || !expected || data.pixels != expected) {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("incomplete PNG image"));
    }
    nlr_pop_jump_callback(true);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_png_obj, 4, 4, s3lcd_png);

// Keep the stream in the per-call encoder from the moment open succeeds.
// Resolve methods lazily so even a missing stream method reaches cleanup.
static void *png_output_open(const char *filename) {
    mp_obj_t args[] = {mp_obj_new_str(filename, strlen(filename)), mp_obj_new_str("w+b", 3)};
    return MP_OBJ_TO_PTR(mp_vfs_open(2, args, (mp_map_t *)&mp_const_empty_map));
}

static void png_output_close(PNGFILE *file) {
    mp_obj_t stream = MP_OBJ_FROM_PTR(file->fHandle);
    file->fHandle = NULL;  // A failing close must not be retried during unwinding.
    mp_obj_t args[2];
    mp_load_method(stream, MP_QSTR_close, args);
    mp_call_method_n_kw(0, 0, args);
}

static int32_t png_output_write(PNGFILE *file, uint8_t *buffer, int32_t length) {
    mp_obj_t args[3];
    mp_load_method(MP_OBJ_FROM_PTR(file->fHandle), MP_QSTR_write, args);
    args[2] = mp_obj_new_bytes(buffer, length);
    mp_obj_t result = mp_call_method_n_kw(1, 0, args);
    if (result == mp_const_none || mp_obj_get_int(result) != length) {
        mp_raise_OSError(MP_EIO);
    }
    return length;
}

static int32_t png_output_read(PNGFILE *file, uint8_t *buffer, int32_t length) {
    // PNGenc reads the compressed data back to compute the IDAT checksum.
    mp_obj_t args[3];
    mp_load_method(MP_OBJ_FROM_PTR(file->fHandle), MP_QSTR_readinto, args);
    args[2] = mp_call_function_1(MP_OBJ_FROM_PTR(&mp_type_bytearray), MP_OBJ_NEW_SMALL_INT(length));
    mp_obj_t result = mp_call_method_n_kw(1, 0, args);
    mp_buffer_info_t data;
    mp_get_buffer_raise(args[2], &data, MP_BUFFER_READ);
    if (result == mp_const_none || mp_obj_get_int(result) != length || data.len < (size_t)length) {
        mp_raise_OSError(MP_EIO);
    }
    memcpy(buffer, data.buf, length);
    return length;
}

static int32_t png_output_seek(PNGFILE *file, int32_t position) {
    mp_obj_t args[4];
    mp_load_method(MP_OBJ_FROM_PTR(file->fHandle), MP_QSTR_seek, args);
    args[2] = mp_obj_new_int(position);
    args[3] = MP_OBJ_NEW_SMALL_INT(SEEK_SET);
    if (mp_obj_get_int(mp_call_method_n_kw(2, 0, args)) != position) {
        mp_raise_OSError(MP_EIO);
    }
    return position;
}

typedef struct {
    nlr_jump_callback_node_t cleanup;
    PNGIMAGE *encoder;
    size_t size_bytes;
} png_output_t;

static void png_output_cleanup(void *context) {
    png_output_t *output = context;
    PNGFILE file = output->encoder->PNGFile;
    m_del(uint8_t, output->encoder, output->size_bytes);
    if (file.fHandle) {
        // Only an earlier exception leaves an open handle here. Preserve it
        // even if the stream also raises while being closed.
        nlr_buf_t nlr;
        if (nlr_push(&nlr) == 0) {
            png_output_close(&file);
            nlr_pop();
        }
    }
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
    if (n_args != 2 && n_args != 6) {
        mp_raise_TypeError(MP_ERROR_TEXT("png_write requires either 1 or 5 arguments"));
    }
    OPTIONAL_ARG(2, mp_int_t, drawing_int, x, 0)
    OPTIONAL_ARG(3, mp_int_t, drawing_int, y, 0)
    OPTIONAL_ARG(4, mp_int_t, drawing_int, width, self->width)
    OPTIONAL_ARG(5, mp_int_t, drawing_int, height, self->height)

    if (width <= 0 || height <= 0 || x < 0 || y < 0 ||
        width > self->width - x || height > self->height - y) {
        return MP_OBJ_NEW_SMALL_INT(0);
    }
    // PNGenc stores a filter byte followed by three bytes per pixel.
    if (width > (PNG_MAX_BUFFERED_PIXELS - 1) / 3) {
        mp_raise_ValueError(MP_ERROR_TEXT("PNG row too wide"));
    }

    // Allocate the encoder and its RGB888 scratch row together.
    size_t size_bytes = sizeof(PNGIMAGE) + 3 * width;
    PNGIMAGE *png = m_malloc(size_bytes);
    png_output_t output = {.encoder = png, .size_bytes = size_bytes};
    nlr_push_jump_callback(&output.cleanup, png_output_cleanup);
    // PNG_openFile zeroes the encoder before calling the open callback.
    if (PNG_openFile(png, filename, png_output_open, png_output_close, png_output_read,
        png_output_write, png_output_seek) != PNG_SUCCESS) {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Error opening output file"));
    }
    int rc = PNG_encodeBegin(png, width, height, PNG_PIXEL_TRUECOLOR, 24, NULL, 9);
    for (int row = 0; row < height && rc == PNG_SUCCESS; ++row) {
        uint16_t *pixels = self->frame_buffer + (y + row) * self->width + x;
        rc = PNG_addRGB565Line(png, pixels, png + 1, row);
    }
    if (rc != PNG_SUCCESS || png->iError != PNG_SUCCESS) {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("PNG encoding failed"));
    }
    int data_size = PNG_close(png);
    nlr_pop_jump_callback(true);
    return mp_obj_new_int(data_size);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_png_write_obj, 2, 6, s3lcd_png_write);


// Floor division rounds negative fractions down. Divide magnitudes first
// to preserve polygon_center's truncation toward zero.
static mp_obj_t centroid_quotient(mp_obj_t moment, mp_obj_t divisor) {
    mp_obj_t zero = MP_OBJ_NEW_SMALL_INT(0);
    bool negative = mp_binary_op(MP_BINARY_OP_LESS, moment, zero) !=
                    mp_binary_op(MP_BINARY_OP_LESS, divisor, zero);
    mp_obj_t quotient = mp_binary_op(MP_BINARY_OP_FLOOR_DIVIDE,
        mp_unary_op(MP_UNARY_OP_ABS, moment), mp_unary_op(MP_UNARY_OP_ABS, divisor));
    return negative ? mp_unary_op(MP_UNARY_OP_NEGATIVE, quotient) : quotient;
}

static mp_obj_t centroid_moment(mp_obj_t sum, mp_obj_t a, mp_obj_t b, mp_obj_t cross) {
    mp_obj_t term = mp_binary_op(MP_BINARY_OP_MULTIPLY, mp_binary_op(MP_BINARY_OP_ADD, a, b), cross);
    return mp_binary_op(MP_BINARY_OP_ADD, sum, term);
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

    if (!poly_len) {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
    }

    // Keep the shoelace sums exact. Even a triangle's first moment can
    // exceed 2^53. MicroPython promotes small integers when needed.
    mp_obj_t twice_area = MP_OBJ_NEW_SMALL_INT(0);
    mp_obj_t moment_x = twice_area, moment_y = twice_area;
    mp_obj_t prev_x = twice_area, prev_y = twice_area;
    for (size_t i = 0; i <= poly_len; i++) {
        size_t count;
        mp_obj_t *point;
        mp_obj_get_array(polygon[i == poly_len ? 0 : i], &count, &point);
        if (count < 2) {
            mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
        }

        mp_obj_t x = mp_obj_is_int(point[0]) ? point[0] : mp_obj_new_int(mp_obj_get_int(point[0]));
        mp_obj_t y = mp_obj_is_int(point[1]) ? point[1] : mp_obj_new_int(mp_obj_get_int(point[1]));
        if (i != 0) {
            mp_obj_t cross = mp_binary_op(MP_BINARY_OP_SUBTRACT,
                mp_binary_op(MP_BINARY_OP_MULTIPLY, prev_x, y),
                mp_binary_op(MP_BINARY_OP_MULTIPLY, prev_y, x));
            twice_area = mp_binary_op(MP_BINARY_OP_ADD, twice_area, cross);
            moment_x = centroid_moment(moment_x, prev_x, x, cross);
            moment_y = centroid_moment(moment_y, prev_y, y, cross);
        }
        prev_x = x;
        prev_y = y;
    }

    if (!mp_obj_is_true(twice_area)) {
        mp_raise_ValueError(MP_ERROR_TEXT("polygon has zero area"));
    }
    mp_obj_t divisor = mp_binary_op(MP_BINARY_OP_MULTIPLY, MP_OBJ_NEW_SMALL_INT(3), twice_area);
    mp_obj_t center[2] = {
        centroid_quotient(moment_x, divisor),
        centroid_quotient(moment_y, divisor),
    };
    return mp_obj_new_tuple(2, center);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_polygon_center_obj, 2, 2, s3lcd_polygon_center);

#include "s3lcd_polygon.h"

typedef struct {
    nlr_jump_callback_node_t cleanup;
    polygon_t polygon;
} polygon_work_t;

static void polygon_cleanup(void *context) {
    polygon_work_t *work = context;
    m_del(point_t, work->polygon.points, work->polygon.length);
}

static mp_obj_t render_polygon(size_t n_args, const mp_obj_t *args, bool filled) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    size_t count;
    mp_obj_t *vertices;
    mp_obj_get_array(args[1], &count, &vertices);
    if (!count || count > INT_MAX || count > SIZE_MAX / sizeof(point_t)) {
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
    }
    mp_int_t x = drawing_int(args[2]);
    mp_int_t y = drawing_int(args[3]);
    OPTIONAL_ARG(4, mp_int_t, mp_obj_get_int, color, WHITE)
    OPTIONAL_ARG(5, mp_int_t, mp_obj_get_int, alpha, 255)
    mp_float_t angle = 0;
    if (n_args > 6) {
        if (mp_obj_is_float(args[6])) {
            angle = mp_obj_float_get(args[6]);
        } else if (mp_obj_is_int(args[6])) {
            angle = (mp_float_t)mp_obj_get_int(args[6]);
        }
    }
    OPTIONAL_ARG(7, mp_int_t, drawing_int, cx, 0)
    OPTIONAL_ARG(8, mp_int_t, drawing_int, cy, 0)

    point_t *points = m_new(point_t, count);
    polygon_work_t work = {.polygon = {count, points}};
    nlr_push_jump_callback(&work.cleanup, polygon_cleanup);
    for (size_t i = 0; i < count; ++i) {
        size_t fields;
        mp_obj_t *vertex;
        mp_obj_get_array(vertices[i], &fields, &vertex);
        if (fields < 2) {
            mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("Polygon data error"));
        }
        points[i].x = polygon_coordinate(mp_obj_get_int(vertex[0]));
        points[i].y = polygon_coordinate(mp_obj_get_int(vertex[1]));
    }
    // Rounding a rotated line can create a spurious triangle.
    if (filled && !has_noncollinear_points(points, count)) {
        nlr_pop_jump_callback(true);
        return mp_const_none;
    }
    if (angle != 0) {
        rotate_polygon(&work.polygon, (point_t){polygon_coordinate(cx), polygon_coordinate(cy)}, angle);
        if (filled && !has_noncollinear_points(points, count)) {
            nlr_pop_jump_callback(true);
            return mp_const_none;
        }
    }
    // Reduce wrapped origins before adding signed vertex coordinates.
    if (self->options & OPTIONS_WRAP_H) x = mod(x, self->width);
    if (self->options & OPTIONS_WRAP_V) y = mod(y, self->height);
    if (filled) {
        polygon_fill(self, &work.polygon, x, y, color, alpha);
    } else {
        polygon_outline(self, points, count, x, y, color, alpha);
    }
    nlr_pop_jump_callback(true);
    return mp_const_none;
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
    return render_polygon(n_args, args, false);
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
    return render_polygon(n_args, args, true);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_fill_polygon_obj, 4, 9, s3lcd_fill_polygon);


// Both arcs use the same signed, rounded vertices. The outer radii stay fixed
// as the stroke grows inward, with a one-pixel stroke following the outer edge.
static mp_obj_t render_arc(const mp_obj_t *args, bool filled) {
    s3lcd_obj_t *self = drawing_display(args[0]);
    mp_int_t x = drawing_int(args[1]);
    mp_int_t y = drawing_int(args[2]);
    mp_int_t start = drawing_int(args[3]);
    mp_int_t end = drawing_int(args[4]);
    mp_int_t segments = drawing_int(args[5]);
    mp_int_t rx = drawing_int(args[6]);
    mp_int_t ry = drawing_int(args[7]);
    mp_int_t width = filled ? 1 : drawing_int(args[8]);
    uint16_t color = mp_obj_get_int(args[filled ? 8 : 9]);

    if (start == end || segments <= 0 || rx <= 0 || ry <= 0 || width <= 0) {
        return mp_const_none;
    }
    // Keep arc tessellation within its existing geometry limits.
    if (segments > UINT16_MAX || rx >= INT16_MAX / 2 || ry >= INT16_MAX / 2 ||
        x < INT16_MIN + rx || x >= INT16_MAX - rx || y < INT16_MIN + ry || y >= INT16_MAX - ry) {
        mp_raise_ValueError(MP_ERROR_TEXT("arc geometry out of range"));
    }

    mp_int_t first = MIN(start, end);
    mp_uint_t sweep = (mp_uint_t)MAX(start, end) - (mp_uint_t)first;
    if (sweep > 360) {
        sweep = 360;
    }
    float start_deg = first % 360;
    bool outline = !filled && width == 1;
    bool ring = !filled && !outline && width <= MIN(rx, ry);
    int count = segments + 1;
    int capacity = ring ? 2 * count + 1 : count + 2;
    point_t *points = m_new(point_t, capacity);
    for (int i = 0; i < count; i++) {
        float angle = (start_deg + (float)sweep * i / segments) * RADIANS;
        float cosine = cosf(angle);
        float sine = sinf(angle);
        points[i] = (point_t) {
            x + (int)roundf(rx * cosine),
            y + (int)roundf(ry * sine),
        };
        if (ring) {
            // Trace the inner boundary backwards to form one closed polygon.
            points[2 * count - 1 - i] = (point_t) {
                x + (int)roundf((rx - width + 1) * cosine),
                y + (int)roundf((ry - width + 1) * sine),
            };
        }
    }
    if (!outline) {
        if (ring) {
            count *= 2;
        } else if (sweep < 360) {
            points[count++] = (point_t) {x, y};
        }
        points[count++] = points[0];
        polygon_t polygon = {count, points};
        polygon_fill(self, &polygon, 0, 0, color, 255);
    }
    for (int i = 1; i < count; i++) {
        line(self, points[i - 1].x, points[i - 1].y,
            points[i].x, points[i].y, color, 255);
    }
    m_del(point_t, points, capacity);
    return mp_const_none;
}

/// .arc(x, y, start, end, segments, rx, ry, width, color)
static mp_obj_t s3lcd_arc(size_t n_args, const mp_obj_t *args) {
    return render_arc(args, false);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_arc_obj, 10, 10, s3lcd_arc);

/// .fill_arc(x, y, start, end, segments, rx, ry, color)
static mp_obj_t s3lcd_fill_arc(size_t n_args, const mp_obj_t *args) {
    return render_arc(args, true);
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
///         * ``None`` for show(), matching the hardware driver.
///         * With frame_time, the remaining delay in milliseconds, including zero.
///
///     * **Raises:**
///         * ``ValueError``: if the buffer is the wrong size.
///         * ``RuntimeError``: for any SDL2 errors.

static void upload_rows(s3lcd_obj_t *self, int dst, int src, int rows) {
    if (!rows) {
        return;
    }
    SDL_Rect rect = {0, dst, self->width, rows};
    const uint16_t *source = self->frame_buffer + src * self->width;
    // Keep the last presented (scrolled and color-transformed) rows for
    // split LCDs and area resampling, including paused debugger redraws.
    uint16_t *snapshot = NULL;
    if (self->view && (self->device->gap_px || self->filter == DEVICE_FILTER_AUTO ||
        self->filter == DEVICE_FILTER_AREA)) {
        snapshot = self->view->pixels + dst * self->width;
        self->view->dirty = true;
    }
    if (!self->inversion_mode && !self->idle_mode) {
        if (snapshot) SDL_memcpy(snapshot, source, (size_t)rows * self->width * sizeof(uint16_t));
        if (SDL_UpdateTexture(self->texture, &rect, source, self->width * 2) != 0) {
            mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("SDL upload: %s"), SDL_GetError());
        }
        return;
    }

    // Transform only the streaming texture, leaving shared framebuf views intact.
    void *pixels;
    int pitch;
    if (SDL_LockTexture(self->texture, &rect, &pixels, &pitch) != 0) {
        mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("SDL texture lock: %s"), SDL_GetError());
    }
    uint16_t invert = self->inversion_mode ? WHITE : BLACK;
    for (int row = 0; row < rows; row++) {
        uint16_t *out = (uint16_t *)((uint8_t *)pixels + row * pitch);
        for (int col = 0; col < self->width; col++) {
            uint16_t color = *source++ ^ invert;
            if (self->idle_mode) {
                // Emulate the eight-color panel mode using each channel's high bit.
                color = ((color & 0x8000) ? RED : 0) | ((color & 0x0400) ? GREEN : 0)
                    | ((color & 0x0010) ? BLUE : 0);
            }
            out[col] = color;
        }
        if (snapshot) SDL_memcpy(snapshot + row * self->width, out, self->width * sizeof(uint16_t));
    }
    SDL_UnlockTexture(self->texture);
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

static mp_obj_t present_frame(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);

    if (!self->win) mp_raise_ValueError(MP_ERROR_TEXT("call init() first"));
    // if show() is called before poll_event() is ever called,
    //  check for SDL_QUIT event and raise SystemExit if found

    if (self->auto_poll_events) {
        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            if (device_shortcut(self, &event)) continue;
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


    OPTIONAL_ARG(1, mp_int_t, mp_obj_get_int, frame_time_ms, 0)
    if (frame_time_ms < 0 || frame_time_ms > INT32_MAX) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid frame interval"));
    }
    OPTIONAL_ARG(2, const char *, mp_obj_str_get_str, path_name, NULL)

    char file_name[PATH_MAX];
    uint32_t delay_ms = 0;

    #if MICROPY_PY_SYS_SETTRACE
    // A failed upload must never expose a partially updated texture.
    debug_window_t *entry = *debug_window_slot(self->win);
    if (entry) entry->presented = NULL;
    #endif
    if (self->offset) {
        int top = self->top, end = top + self->rows, offset = self->offset;
        upload_rows(self, 0, 0, top);
        upload_rows(self, top, top + offset, self->rows - offset);
        upload_rows(self, end - offset, top, offset);
        upload_rows(self, end, end, self->height - end);
    } else {
        upload_rows(self, 0, 0, self->height);
    }

    // Draw the LCD and optional device without modifying framebuffer pixels.
    if (draw_window(self->renderer, self->texture, self->device, self->background, self->view) != 0) {
        mp_raise_msg_varg(&mp_type_RuntimeError, MP_ERROR_TEXT("SDL_RenderCopy error: %s"), SDL_GetError());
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
    #if MICROPY_PY_SYS_SETTRACE
    if (entry) entry->presented = self->texture;
    #endif
    // Anchor the next frame to the end of the caller's requested sleep.
    // A sleep can return a tick early. Treat that as zero elapsed time,
    // using SDL's wrap-safe comparison for the 32-bit tick counter.
    uint32_t now_ms = SDL_GetTicks();
    uint32_t elapsed_ms = SDL_TICKS_PASSED(now_ms, self->last_show_ms)
        ? now_ms - self->last_show_ms : 0;
    if (elapsed_ms < (uint32_t)frame_time_ms) {
        delay_ms = frame_time_ms - elapsed_ms;
    }
    self->last_show_ms = now_ms + delay_ms;
    return n_args == 1 ? mp_const_none : mp_obj_new_int(delay_ms);
}

static mp_obj_t s3lcd_show(size_t n_args, const mp_obj_t *args) {
    require_dma_idle(MP_OBJ_TO_PTR(args[0]));
    return present_frame(n_args, args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_show_obj, 1, 3, s3lcd_show);

/// .poll_event()
/// Return one event tuple or None. SDL_QUIT raises SystemExit.
static mp_obj_t s3lcd_poll_event(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    // Tuple layouts are documented in sphinx/input.rst.
    SDL_Event event;
    self->auto_poll_events = false;
    while (SDL_PollEvent(&event)) {
        if (device_shortcut(self, &event)) continue;
        switch (event.type) {
            case SDL_KEYDOWN:
            case SDL_KEYUP: {
                const char *keyname = SDL_GetKeyName(event.key.keysym.sym);
                mp_obj_t result[3] = {
                    mp_obj_new_int(event.type),
                    mp_obj_new_str(keyname, strlen(keyname)),
                    mp_obj_new_int(event.key.keysym.mod)
                };
                return mp_obj_new_tuple(3, result);
            }

            case SDL_MOUSEMOTION: {
                int x = event.motion.x, y = event.motion.y;
                int dx = event.motion.xrel, dy = event.motion.yrel;
                if (self->device) {
                    device_mouse(self, &x, &y, &dx, &dy);
                } else {
                    x /= self->x_scale;
                    y /= self->y_scale;
                    dx /= self->x_scale;
                    dy /= self->y_scale;
                }
                mp_obj_t mouse_motion[6] = {
                    mp_obj_new_int(event.type),
                    mp_obj_new_int(x),
                    mp_obj_new_int(y),
                    mp_obj_new_int(dx),
                    mp_obj_new_int(dy),
                    mp_obj_new_int(event.motion.state)
                };
                return mp_obj_new_tuple(6, mouse_motion);
            }

            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP: {
                int x = event.button.x, y = event.button.y;
                if (self->device) {
                    device_mouse(self, &x, &y, NULL, NULL);
                } else {
                    x /= self->x_scale;
                    y /= self->y_scale;
                }
                mp_obj_t mouse_button[4] = {
                    mp_obj_new_int(event.type),
                    mp_obj_new_int(x),
                    mp_obj_new_int(y),
                    mp_obj_new_int(event.button.button)
                };
                return mp_obj_new_tuple(4, mouse_button);
            }

            case SDL_MOUSEWHEEL: {
                mp_obj_t mouse_wheel[8] = {
                    mp_obj_new_int(event.type),
                    mp_obj_new_int(event.wheel.x),
                    mp_obj_new_int(event.wheel.y),
                    mp_obj_new_int(event.wheel.direction),
                    // Reserved slots must contain real Python objects.
                    mp_const_none, mp_const_none, mp_const_none, mp_const_none,
                };
                return mp_obj_new_tuple(8, mouse_wheel);
            }

            case SDL_QUIT:
                mp_raise_msg(&mp_type_SystemExit, MP_ERROR_TEXT("Window closed"));
                break;
        }
        mp_obj_t event_type[1] = {
            mp_obj_new_int(event.type)
        };
        return mp_obj_new_tuple(1, event_type);
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_poll_event_obj, 1, 1, s3lcd_poll_event);

/// .save(filename)
/// Save the last presented texture at renderer output size as a BMP.
/// Use png_write() to save logical framebuffer pixels.
static mp_obj_t s3lcd_save(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);


    if (!self->win) mp_raise_ValueError(MP_ERROR_TEXT("call init() first"));
    if (draw_window(self->renderer, self->texture, self->device, self->background, self->view)) {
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
    require_command_io(self);
    mp_int_t top = drawing_int(args[1]), rows = drawing_int(args[2]);
    mp_int_t bottom = drawing_int(args[3]);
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
    require_command_io(self);
    self->offset = mod(drawing_int(args[1]) % self->rows - self->top, self->rows);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_vscsad_obj, 2, 2, s3lcd_vscsad);

///
/// #### .deinit()
/// Close SDL resources. Existing framebuffer views remain valid.

static mp_obj_t s3lcd_deinit(size_t n_args, const mp_obj_t *args) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    require_dma_idle(self);
    if (self->win) release_window(self);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_deinit_obj, 1, 1, s3lcd_deinit);

static mp_obj_t s3lcd_scancode_from_name(mp_obj_t self_in, mp_obj_t name_in) {
    UNUSED(self_in);
    return mp_obj_new_int(SDL_GetScancodeFromName(mp_obj_str_get_str(name_in)));
}
static MP_DEFINE_CONST_FUN_OBJ_2(s3lcd_scancode_from_name_obj, s3lcd_scancode_from_name);

    static mp_obj_t s3lcd_get_mouse(mp_obj_t self_in) {
        s3lcd_obj_t *self = MP_OBJ_TO_PTR(self_in);
        int x = s3lcd_mouse_x, y = s3lcd_mouse_y;
        if (self->device) {
            SDL_Window *focus = SDL_GetMouseFocus();
            if (focus && focus != self->win) {
                x = y = -1;
            } else {
                SDL_GetMouseState(&x, &y);
                device_mouse(self, &x, &y, NULL, NULL);
            }
        }
        mp_obj_t items[2] = {mp_obj_new_int(x), mp_obj_new_int(y)};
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

static mp_obj_t s3lcd_poll(mp_obj_t obj) {
    s3lcd_obj_t *self = opened(obj);
    self->auto_poll_events = false;
    SDL_Event e;
    while (!self->closed && SDL_PollEvent(&e)) {
        if (device_shortcut(self, &e)) continue;
        if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) {
            self->closed = true;
        } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_EXPOSED) {
            present_frame(1, &obj);
        } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            return mp_obj_new_str_from_cstr(SDL_GetKeyName(e.key.keysym.sym));
        }
    }
    return self->closed ? MP_OBJ_NEW_QSTR(MP_QSTR_Quit) : mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_poll_obj, s3lcd_poll);

static mp_obj_t s3lcd_title(mp_obj_t obj, mp_obj_t text) {
    SDL_SetWindowTitle(opened(obj)->win, mp_obj_str_get_str(text));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(s3lcd_title_obj, s3lcd_title);

// Consume events and return one coherent snapshot, including short button taps.
static mp_obj_t s3lcd_controls(mp_obj_t obj) {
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
        if (device_shortcut(self, &e)) continue;
        if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) {
            close = true;
        } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_EXPOSED) {
            present_frame(1, &obj);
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
    } else if (self->scan && !self->pad) {
        // Report one disconnected sample before selecting a replacement pad.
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
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_controls_obj, s3lcd_controls);


static mp_int_t s3lcd_buffer(mp_obj_t obj, mp_buffer_info_t *buf, mp_uint_t flags) {
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(obj);
    return mp_get_buffer(self->pixels, buf, flags) ? 0 : 1;
}

typedef struct {
    nlr_jump_callback_node_t cleanup;
    s3lcd_obj_t *display;
    uint16_t *alternate;
} pipeline_guard_t;

static void pipeline_cleanup(void *context) {
    pipeline_guard_t *guard = context;
    SDL_free(guard->alternate);
    guard->display->pipeline_active = false;
}

static mp_obj_t s3lcd_pipeline(mp_obj_t obj, mp_obj_t draw, mp_obj_t count) {
    s3lcd_obj_t *self = opened(obj);
    require_dma_idle(self);
    if (self->rgb_bus || self->software_rotation || self->dual_cs) {
        mp_raise_ValueError(MP_ERROR_TEXT("expected single SPI or I80 display without software rotation"));
    }
    if (!mp_obj_is_callable(draw)) {
        mp_raise_TypeError(MP_ERROR_TEXT("expected draw callback"));
    }
    mp_int_t frames = mp_obj_get_int(count);
    if (frames < 1) mp_raise_ValueError(MP_ERROR_TEXT("expected positive frame count"));
    pipeline_guard_t guard = {.display = self};
    if (frames > 1) {
        guard.alternate = SDL_calloc(1, self->frame_buffer_size_bytes);
        if (!guard.alternate) mp_raise_OSError(MP_ENOMEM);
    }
    nlr_push_jump_callback(&guard.cleanup, pipeline_cleanup);
    self->pipeline_active = true;
    for (mp_int_t i = 0; i < frames; i++) {
        mp_call_function_0(draw);
        present_frame(1, &obj);
        if (i + 1 < frames) {
            // Alternate frame contents without invalidating exported framebuf views.
            for (size_t j = 0; j < self->frame_buffer_size_bytes / sizeof(uint16_t); ++j) {
                uint16_t pixel = self->frame_buffer[j];
                self->frame_buffer[j] = guard.alternate[j];
                guard.alternate[j] = pixel;
            }
        }
    }
    nlr_pop_jump_callback(true);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_3(s3lcd_pipeline_obj, s3lcd_pipeline);

static mp_obj_t s3lcd_scroll_dma(size_t n, const mp_obj_t *args) {
    require_dma_idle(MP_OBJ_TO_PTR(args[0]));
    return s3lcd_scroll(n, args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_scroll_dma_obj, 3, 4, s3lcd_scroll_dma);

static mp_obj_t s3lcd_show_scroll_dma(size_t n, const mp_obj_t *args) {
    require_dma_idle(MP_OBJ_TO_PTR(args[0]));
    return scroll_impl(n, args, true);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_show_scroll_dma_obj, 3, 4, s3lcd_show_scroll_dma);

static const mp_rom_map_elem_t s3lcd_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_controls), MP_ROM_PTR(&s3lcd_controls_obj)},
    {MP_ROM_QSTR(MP_QSTR_title), MP_ROM_PTR(&s3lcd_title_obj)},
    {MP_ROM_QSTR(MP_QSTR_poll), MP_ROM_PTR(&s3lcd_poll_obj)},
    {MP_ROM_QSTR(MP_QSTR___del__), MP_ROM_PTR(&s3lcd_deinit_obj)},
    {MP_ROM_QSTR(MP_QSTR_scroll_dma), MP_ROM_PTR(&s3lcd_scroll_dma_obj)},
    {MP_ROM_QSTR(MP_QSTR_show_scroll_dma), MP_ROM_PTR(&s3lcd_show_scroll_dma_obj)},
    {MP_ROM_QSTR(MP_QSTR_pipeline), MP_ROM_PTR(&s3lcd_pipeline_obj)},
    {MP_ROM_QSTR(MP_QSTR_write), MP_ROM_PTR(&s3lcd_write_obj)},
    {MP_ROM_QSTR(MP_QSTR_write_len), MP_ROM_PTR(&s3lcd_write_len_obj)},
    {MP_ROM_QSTR(MP_QSTR_inversion_mode), MP_ROM_PTR(&s3lcd_inversion_mode_obj)},
    {MP_ROM_QSTR(MP_QSTR_idle_mode), MP_ROM_PTR(&s3lcd_idle_mode_obj)},
    {MP_ROM_QSTR(MP_QSTR_dma_buffers), MP_ROM_PTR(&s3lcd_dma_buffers_obj)},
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
    buffer, s3lcd_buffer,
    print, s3lcd_print,
    make_new, s3lcd_make_new,
    locals_dict, &s3lcd_locals_dict);

// Typed placeholders distinguish ESPLCD(bus, w, h) from Display(w, h, scale).
// Bus wiring, timing and transfer options have no effect on the SDL renderer.
static mp_obj_t s3lcd_bus_make_new(const mp_obj_type_t *type, size_t n_args,
    size_t n_kw, const mp_obj_t *all_args) {
    return MP_OBJ_FROM_PTR(mp_obj_malloc(mp_obj_base_t, type));
}

static MP_DEFINE_CONST_OBJ_TYPE(s3lcd_spi_bus_type, MP_QSTR_SPI_BUS, MP_TYPE_FLAG_NONE,
    make_new, s3lcd_bus_make_new);
static MP_DEFINE_CONST_OBJ_TYPE(s3lcd_i80_bus_type, MP_QSTR_I80_BUS, MP_TYPE_FLAG_NONE,
    make_new, s3lcd_bus_make_new);
static MP_DEFINE_CONST_OBJ_TYPE(s3lcd_rgb_bus_type, MP_QSTR_RGB_BUS, MP_TYPE_FLAG_NONE,
    make_new, s3lcd_bus_make_new);

static bool is_display_bus(mp_obj_t obj) {
    return mp_obj_is_type(obj, &s3lcd_spi_bus_type) || mp_obj_is_type(obj, &s3lcd_i80_bus_type)
        || mp_obj_is_type(obj, &s3lcd_rgb_bus_type);
}

static void configure_rotations(s3lcd_obj_t *self, mp_obj_t table, mp_int_t width, mp_int_t height) {
    size_t count = 4;
    mp_obj_t *entries = NULL;
    if (table != mp_const_none) {
        mp_obj_get_array(table, &count, &entries);
        if (!count || count > UINT8_MAX) {
            mp_raise_ValueError(MP_ERROR_TEXT("expected 1 to 255 rotations"));
        }
    }
    self->rotation_count = count;
    self->rotations = m_new(s3lcd_rotation_t, count);
    for (size_t r = 0; r < count; ++r) {
        mp_int_t w = r & 1 ? height : width;
        mp_int_t h = r & 1 ? width : height;
        if (entries) {
            mp_obj_t *entry;
            mp_obj_get_array_fixed_n(entries[r], 7, &entry);
            w = mp_obj_get_int(entry[0]);
            h = mp_obj_get_int(entry[1]);
            // Gaps and mirror flags describe panel wiring. All orientations
            // share the same storage, including any existing framebuffer views.
            if (w < 1 || h < 1 || w > 8192 || h > 8192 || w * h != width * height) {
                mp_raise_ValueError(MP_ERROR_TEXT("invalid rotation dimensions"));
            }
        }
        self->rotations[r] = (s3lcd_rotation_t){w, h};
    }
}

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
        ARG_device,
        ARG_window_flags,
        ARG_render_flags,
        ARG_options,
        ARG_bus,
        ARG_rotation,
        ARG_rotations,
        ARG_dma_rows,
        ARG_software_rotation,
        ARG_dual_cs,
        ARG_filter,
    };

    static const mp_arg_t allowed_args[] = {
        {MP_QSTR_width, MP_ARG_INT | MP_ARG_REQUIRED, {.u_int = 0}},
        {MP_QSTR_height, MP_ARG_INT | MP_ARG_REQUIRED, {.u_int = 0}},
        {MP_QSTR_scale, MP_ARG_OBJ, {.u_obj = MP_OBJ_NULL}},
        {MP_QSTR_x, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = SDL_WINDOWPOS_CENTERED}},
        {MP_QSTR_y, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = SDL_WINDOWPOS_CENTERED}},
        {MP_QSTR_x_scale, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = -1}},
        {MP_QSTR_y_scale, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = -1}},
        {MP_QSTR_title, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = MP_OBJ_NULL}},
        {MP_QSTR_device, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = MP_OBJ_NULL}},
        {MP_QSTR_window_flags, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = SDL_WINDOW_SHOWN}},
        {MP_QSTR_render_flags, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = 0}},
        {MP_QSTR_options, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = 0}},
        {MP_QSTR_bus, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = MP_OBJ_NULL}},
        {MP_QSTR_rotation, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = 0}},
        {MP_QSTR_rotations, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = mp_const_none}},
        {MP_QSTR_dma_rows, MP_ARG_INT | MP_ARG_KW_ONLY, {.u_int = 16}},
        {MP_QSTR_software_rotation, MP_ARG_BOOL | MP_ARG_KW_ONLY, {.u_bool = false}},
        {MP_QSTR_dual_cs, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = mp_const_none}},
        {MP_QSTR_filter, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = MP_OBJ_NULL}},
        // Accept panel-specific settings without applying electrical corrections.
        {MP_QSTR_reset, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = MP_OBJ_NULL}},
        {MP_QSTR_custom_init, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = MP_OBJ_NULL}},
        {MP_QSTR_color_space, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = MP_OBJ_NULL}},
        {MP_QSTR_inversion_mode, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = MP_OBJ_NULL}},
        {MP_QSTR_idle_mode, MP_ARG_OBJ | MP_ARG_KW_ONLY, {.u_obj = MP_OBJ_NULL}},
    };

    bool positional_bus = n_args && is_display_bus(all_args[0]);
    mp_obj_t bus = positional_bus ? all_args[0] : MP_OBJ_NULL;
    if (positional_bus) {
        ++all_args;
        --n_args;
        mp_arg_check_num(n_args, 0, 0, 2, false);
    }
    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all_kw_array(n_args, n_kw, all_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    if (args[ARG_bus].u_obj != MP_OBJ_NULL && (positional_bus || !is_display_bus(args[ARG_bus].u_obj))) {
        mp_raise_TypeError(MP_ERROR_TEXT("invalid or duplicate display bus"));
    }

    if (!positional_bus) bus = args[ARG_bus].u_obj;
    if (args[ARG_dma_rows].u_int < 1 || args[ARG_dma_rows].u_int > UINT16_MAX) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid dma_rows"));
    }

    // Get the currently running script name if any
    const char *title = get_current_script_name();

    if (title == NULL || title[0] == '\0') {
        title = "MicroPython";
    }

    mp_int_t w = args[ARG_width].u_int, h = args[ARG_height].u_int;
    const s3lcd_device_t *device = resolve_device(args[ARG_device].u_obj);
    mp_obj_t requested = args[ARG_scale].u_obj;
    mp_int_t sx = args[ARG_x_scale].u_int, sy = args[ARG_y_scale].u_int;
    mp_int_t scale = 1;
    double startup_scale = device ? 2.0 : 1.0;
    double dpi_override = 0;
    bool pixel_scale = false;
    device_filter_t filter = DEVICE_FILTER_AUTO;
    mp_obj_t filter_arg = args[ARG_filter].u_obj;
    if (!device) {
        if (filter_arg != MP_OBJ_NULL) mp_raise_ValueError(MP_ERROR_TEXT("filter requires a virtual device"));
        if (requested != MP_OBJ_NULL) scale = mp_obj_get_int(requested);
    } else {
        filter = device_filter(filter_arg == MP_OBJ_NULL ? SDL_getenv("S3LCD_FILTER") : mp_obj_str_get_str(filter_arg));
        const char *dpi = SDL_getenv("S3LCD_DPI");
        if (dpi && *dpi) {
            char *end;
            dpi_override = strtod(dpi, &end);
            if (*end || !(dpi_override >= 1 && dpi_override <= 10000)) {
                mp_raise_ValueError(MP_ERROR_TEXT("invalid S3LCD_DPI"));
            }
        }
        if (requested != MP_OBJ_NULL) {
            pixel_scale = mp_obj_is_str(requested) && !SDL_strcasecmp(mp_obj_str_get_str(requested), "pixel");
            if (!pixel_scale) startup_scale = mp_obj_get_float(requested);
        } else if (sx != -1 || sy != -1) {
            startup_scale = sx == -1 ? 1 : sx;
        } else {
            const char *value = SDL_getenv("S3LCD_SCALE");
            if (value && !SDL_strcasecmp(value, "pixel")) {
                pixel_scale = true;
            } else if (value && *value) {
                char *end;
                startup_scale = strtod(value, &end);
                if (*end) mp_raise_ValueError(MP_ERROR_TEXT("invalid S3LCD_SCALE"));
            }
        }
        if (!(startup_scale >= DEVICE_MIN_SCALE && startup_scale <= DEVICE_MAX_SCALE)) {
            mp_raise_ValueError(MP_ERROR_TEXT("device scale must be between 0.1 and 16"));
        }
        if ((pixel_scale && (sx != -1 || sy != -1)) ||
            (sx != -1 && sx != startup_scale) || (sy != -1 && sy != startup_scale) ||
            (requested == MP_OBJ_NULL && sx != sy)) {
            mp_raise_ValueError(MP_ERROR_TEXT("device requires uniform scaling"));
        }
    }
    if (sx == -1) sx = scale;
    if (sy == -1) sy = scale;
    if (scale < 1 || scale > 16 || sx < 1 || sx > 16 || sy < 1 || sy > 16 ||
        w < 1 || h < 1 || w > 8192 || h > 8192) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid display size or scale"));
    }
    s3lcd_obj_t *self = mp_obj_malloc_with_finaliser(s3lcd_obj_t, type);
    memset(self, 0, sizeof(*self));
    self->base.type = type;
    self->rgb_bus = bus != MP_OBJ_NULL && mp_obj_is_type(bus, &s3lcd_rgb_bus_type);
    self->dma_rows = args[ARG_dma_rows].u_int;
    self->software_rotation = args[ARG_software_rotation].u_bool;
    self->dual_cs = args[ARG_dual_cs].u_obj != mp_const_none;
    configure_rotations(self, args[ARG_rotations].u_obj, w, h);
    self->x = args[ARG_x].u_int;
    self->y = args[ARG_y].u_int;
    self->device = device;
    self->filter = filter;
    self->pixel_scale = pixel_scale;
    self->startup_scale = startup_scale;
    self->dpi_override = dpi_override;
    self->x_scale = sx;
    self->y_scale = sy;
    apply_rotation(self, args[ARG_rotation].u_int);
    self->title_obj = args[ARG_title].u_obj;
    if (!self->title_obj) self->title_obj = mp_obj_new_str_from_cstr(title);
    self->title = mp_obj_str_get_str(self->title_obj);
    self->window_flags = args[ARG_window_flags].u_int;
    self->render_flags = args[ARG_render_flags].u_int;
    self->options = args[ARG_options].u_int & 0xff;

    self->frame_buffer_size_bytes = self->width * self->height * 2;
    self->pixels = mp_call_function_1(MP_OBJ_FROM_PTR(&mp_type_bytearray),
        MP_OBJ_NEW_SMALL_INT(self->frame_buffer_size_bytes));
    mp_buffer_info_t buf;
    mp_get_buffer_raise(self->pixels, &buf, MP_BUFFER_WRITE);
    self->frame_buffer = buf.buf;
    return MP_OBJ_FROM_PTR(self);
}

// Accumulate simulated cycles at the configured rate across frequency changes.
static mp_uint_t s3lcd_frequency_hz = 240000000;
static uint64_t s3lcd_cycle_origin;
static mp_uint_t s3lcd_cycle_offset;

static mp_uint_t cycles_at(uint64_t counter) {
    uint64_t elapsed = counter - s3lcd_cycle_origin;
    uint64_t rate = SDL_GetPerformanceFrequency();
    return s3lcd_cycle_offset + elapsed / rate * s3lcd_frequency_hz
        + elapsed % rate * s3lcd_frequency_hz / rate;
}

mp_uint_t s3lcd_ticks_cpu(void) {
    return cycles_at(SDL_GetPerformanceCounter());
}

static mp_obj_t s3lcd_freq(size_t n_args, const mp_obj_t *args) {
    if (!n_args) {
        return mp_obj_new_int(s3lcd_frequency_hz);
    }
    // ESP32-S3 truncates to whole MHz before checking the supported rates.
    mp_int_t mhz = mp_obj_get_int(args[0]) / 1000000;
    if (mhz != 20 && mhz != 40 && mhz != 80 && mhz != 160 && mhz != 240) {
        mp_raise_ValueError(MP_ERROR_TEXT("frequency must be 20, 40, 80, 160 or 240 MHz"));
    }
    uint64_t now = SDL_GetPerformanceCounter();
    s3lcd_cycle_offset = cycles_at(now);
    s3lcd_cycle_origin = now;
    s3lcd_frequency_hz = mhz * 1000000;
    return mp_const_none;
}
MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_freq_obj, 0, 1, s3lcd_freq);

mp_uint_t s3lcd_pin_ioctl(mp_obj_t self_in, mp_uint_t request, mp_uint_t arg, int *errcode);
const mp_pin_p_t sdl_pin_p = {
    .ioctl = s3lcd_pin_ioctl,
};
const mp_pin_p_t s3lcd_pin_protocol = {
    .ioctl = s3lcd_pin_ioctl,
};

enum {
    PIN_PULL_NONE = 0,
    PIN_PULL_UP = 1,
    PIN_PULL_DOWN = 2,
};

static int pin_pull(mp_obj_t pull) {
    if (pull == mp_const_none) {
        return PIN_PULL_NONE;
    }
    mp_int_t value = mp_obj_get_int(pull);
    if (value < PIN_PULL_NONE || value > PIN_PULL_DOWN) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid pin pull"));
    }
    return value;
}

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

mp_obj_t s3lcd_pin_make_new(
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
        {MP_QSTR_pull,  MP_ARG_OBJ,                  {.u_obj = mp_const_none }},
        {MP_QSTR_value, MP_ARG_KW_ONLY | MP_ARG_INT, {.u_int = 0 }},
        {MP_QSTR_alt,   MP_ARG_KW_ONLY | MP_ARG_INT, {.u_int = 0}},
    };

    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all_kw_array(n_args, n_kw, all_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    s3lcd_pin_obj_t *self = m_new_obj(s3lcd_pin_obj_t);
    self->base.type = type;
    self->pin_id = args[ARG_id].u_int;
    self->key_bind = SDL_SCANCODE_UNKNOWN;
    self->mouse_bind = 0;
    self->pull = pin_pull(args[ARG_pull].u_obj);
    return MP_OBJ_FROM_PTR(self);
}

//
// Print implementation for SdlPin
//

void s3lcd_pin_print(mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind) {
    (void)kind;
    s3lcd_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);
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

static mp_obj_t s3lcd_pin_value(size_t n_args, const mp_obj_t *args) {
    if (n_args == 2) {
        int v = mp_obj_get_int(args[1]);
        (void)v;
        return mp_const_none;
    }
    int err = 0;
    mp_uint_t res = s3lcd_pin_ioctl(args[0], MP_PIN_READ, 0, &err);
    return mp_obj_new_int((int)res);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_pin_value_obj, 1, 2, s3lcd_pin_value);


// machine.Pin supports pin() and pin(level) as aliases for value().
static mp_obj_t s3lcd_pin_call(mp_obj_t obj, size_t n_args, size_t n_kw, const mp_obj_t *args) {
    mp_arg_check_num(n_args, n_kw, 0, 1, false);
    mp_obj_t values[] = {obj, n_args ? args[0] : mp_const_none};
    return s3lcd_pin_value(n_args + 1, values);
}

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

static mp_obj_t s3lcd_pin_init(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw) {
    s3lcd_pin_obj_t *self = MP_OBJ_TO_PTR(pos_args[0]);

    // positional: pos_args[1] may be mode, pos_args[2] may be pull
    if (n_args > 2) {
        // pos_args includes self at index 0
        self->pull = pin_pull(pos_args[2]);
        return mp_const_none;
    }

    // keywords: look up 'pull' in kw map if provided
    if (kw != NULL) {
        mp_map_elem_t *elem = mp_map_lookup(kw, MP_OBJ_NEW_QSTR(MP_QSTR_pull), MP_MAP_LOOKUP);
        if (elem != NULL && elem->value != MP_OBJ_NULL) {
            self->pull = pin_pull(elem->value);
        }
    }

    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_KW(s3lcd_pin_init_obj, 1, s3lcd_pin_init);


/// ####  Pin.deinit(id)
/// Disables the specified virual pin.
///
///     * **Required Parameters:**
///         * ``id``: Virutal pPin to disable.
///

static mp_obj_t s3lcd_pin_deinit(mp_obj_t self_in) {
    (void)self_in;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_pin_deinit_obj, s3lcd_pin_deinit);

/// ####  Pin.bind_key(id)
/// Binds the virtual pin to a keyobard button using it's SDL2 Keyname or Scancode.
///
///     * **Required Parameters:**
///         * ``id``: Virutal pPin to disable.
///         * ``key`` : SDL2 Keyname or Scancode.
///

static mp_obj_t s3lcd_pin_bind_key(mp_obj_t self_in, mp_obj_t key_obj) {
    s3lcd_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);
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
        mp_int_t code = mp_obj_get_int(key_obj);
        if (code < 0 || code >= SDL_NUM_SCANCODES) {
            mp_raise_ValueError(MP_ERROR_TEXT("invalid keyboard scancode"));
        }
        new_sc = (SDL_Scancode)code;
    }
    self->key_bind = new_sc;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(s3lcd_pin_bind_key_obj, s3lcd_pin_bind_key);


/// ####  Pin.bind_mouse(id)
/// Binds the virtual pin to a mouse button.
///
///     * **Required Parameters:**
///         * ``id``: Virutal pPin to disable.
///         * ``button`` : Mouse button number.
///

static mp_obj_t s3lcd_pin_bind_mouse(mp_obj_t self_in, mp_obj_t btn_obj) {
    s3lcd_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_int_t new_btn = mp_obj_get_int(btn_obj);
    // Zero unbinds the pin. SDL numbers the 32 button mask bits from one.
    if (new_btn < 0 || new_btn > 32) {
        mp_raise_ValueError(MP_ERROR_TEXT("invalid mouse button"));
    }
    self->mouse_bind = new_btn;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(s3lcd_pin_bind_mouse_obj, s3lcd_pin_bind_mouse);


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

static mp_obj_t s3lcd_pin_set_pull(mp_obj_t self_in, mp_obj_t pull_obj) {
    s3lcd_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);
    self->pull = pin_pull(pull_obj);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(s3lcd_pin_set_pull_obj, s3lcd_pin_set_pull);

static mp_obj_t s3lcd_pin_info(mp_obj_t self_in) {
    s3lcd_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_obj_t items[3];
    items[0] = mp_obj_new_int(self->pull);
    items[1] = mp_obj_new_int((int)self->key_bind);
    items[2] = mp_obj_new_int(self->mouse_bind);
    return mp_obj_new_tuple(3, items);
}
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_pin_info_obj, s3lcd_pin_info);


static const mp_rom_map_elem_t s3lcd_pin_locals_dict_table[] = {
    { MP_ROM_QSTR(MP_QSTR_value), MP_ROM_PTR(&s3lcd_pin_value_obj) },
    { MP_ROM_QSTR(MP_QSTR_init), MP_ROM_PTR(&s3lcd_pin_init_obj) },
    { MP_ROM_QSTR(MP_QSTR_deinit), MP_ROM_PTR(&s3lcd_pin_deinit_obj) },
    { MP_ROM_QSTR(MP_QSTR_bind_key), MP_ROM_PTR(&s3lcd_pin_bind_key_obj) },
    { MP_ROM_QSTR(MP_QSTR_bind_mouse), MP_ROM_PTR(&s3lcd_pin_bind_mouse_obj) },
    { MP_ROM_QSTR(MP_QSTR_set_pull), MP_ROM_PTR(&s3lcd_pin_set_pull_obj) },
    { MP_ROM_QSTR(MP_QSTR_info), MP_ROM_PTR(&s3lcd_pin_info_obj) },
    { MP_ROM_QSTR(MP_QSTR_IN), MP_ROM_INT(0) },
    { MP_ROM_QSTR(MP_QSTR_OUT), MP_ROM_INT(1) },
    { MP_ROM_QSTR(MP_QSTR_PULL_NONE), MP_ROM_INT(PIN_PULL_NONE) },
    { MP_ROM_QSTR(MP_QSTR_PULL_UP), MP_ROM_INT(PIN_PULL_UP) },
    { MP_ROM_QSTR(MP_QSTR_PULL_DOWN), MP_ROM_INT(PIN_PULL_DOWN) },
};
static MP_DEFINE_CONST_DICT(s3lcd_pin_locals_dict, s3lcd_pin_locals_dict_table);

MP_DEFINE_CONST_OBJ_TYPE(
    s3lcd_pin_type,
    MP_QSTR_Pin,
    MP_TYPE_FLAG_NONE,
    print, s3lcd_pin_print,
    make_new, s3lcd_pin_make_new,
    call, s3lcd_pin_call,
    protocol, &s3lcd_pin_protocol,
    locals_dict, &s3lcd_pin_locals_dict);

static mp_obj_t s3lcd_map_bits(size_t n, const mp_obj_t *args) {
    // A display can itself supply the source bits. In that case args[2] is the width.
    if (n >= 4 && mp_obj_is_type(args[0], &s3lcd_type) && !mp_obj_is_int(args[2])) {
        return s3lcd_map_bitarray_to_rgb565(n, args);
    }
    mp_arg_check_num(n, 0, 3, 5, false);
    mp_obj_t method_args[6] = {mp_const_none};
    memcpy(method_args + 1, args, n * sizeof(mp_obj_t));
    return s3lcd_map_bitarray_to_rgb565(n + 1, method_args);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(s3lcd_map_bits_obj, 3, 6, s3lcd_map_bits);

#if MICROPY_PY_SYS_SETTRACE
// Query the buffer protocol without probing writability by storing a value.
// Native integer widths (notably long) differ between Linux and Windows.
static mp_obj_t s3lcd_debug_buffer_format(mp_obj_t obj) {
    mp_buffer_info_t buffer;
    if (!mp_get_buffer(obj, &buffer, MP_BUFFER_WRITE)) {
        return mp_const_none;
    }
    const char typecode = buffer.typecode == BYTEARRAY_TYPECODE ? 'B' : buffer.typecode;
    if (!typecode || !strchr("bBhHiIlLqQfd", typecode)) {
        return mp_const_none;
    }
    mp_obj_t format[] = {
        mp_obj_new_str(&typecode, 1),
        mp_obj_new_int_from_uint(mp_binary_get_size('@', typecode, NULL)),
    };
    return mp_obj_new_tuple(MP_ARRAY_SIZE(format), format);
}
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_debug_buffer_format_obj, s3lcd_debug_buffer_format);

// Return a detached snapshot. Never expose SDL handles, the resizable backing
// bytearray, or operations that consume events or change display state.
static mp_obj_t s3lcd_debug_fields(mp_obj_t obj) {
    if (mp_obj_is_type(obj, &s3lcd_type)) {
        const s3lcd_obj_t *self = MP_OBJ_TO_PTR(obj);
        mp_obj_t fields = mp_obj_new_dict(23);
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_width), mp_obj_new_int(self->width));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_height), mp_obj_new_int(self->height));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_rotation), mp_obj_new_int(self->rotation));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_rotation_count), mp_obj_new_int(self->rotation_count));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_x_scale), mp_obj_new_int(self->x_scale));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_y_scale), mp_obj_new_int(self->y_scale));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_options), mp_obj_new_int(self->options));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_frame_buffer_size_bytes),
            mp_obj_new_int_from_uint(self->frame_buffer_size_bytes));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_initialized), mp_obj_new_bool(self->win != NULL));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_title),
            self->win ? mp_obj_new_str_from_cstr(SDL_GetWindowTitle(self->win)) : self->title_obj);
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_closed), mp_obj_new_bool(self->closed));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_auto_poll_events), mp_obj_new_bool(self->auto_poll_events));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_inversion_mode), mp_obj_new_bool(self->inversion_mode));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_idle_mode), mp_obj_new_bool(self->idle_mode));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_pipeline_active), mp_obj_new_bool(self->pipeline_active));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_rgb_bus), mp_obj_new_bool(self->rgb_bus));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_software_rotation), mp_obj_new_bool(self->software_rotation));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_dual_cs), mp_obj_new_bool(self->dual_cs));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_dma_rows), mp_obj_new_int(self->dma_rows));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_dma_buffers), mp_obj_new_int(self->dma_buffer_count));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_scroll_top), mp_obj_new_int(self->top));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_scroll_rows), mp_obj_new_int(self->rows));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_scroll_offset), mp_obj_new_int(self->offset));
        return fields;
    }
    if (mp_obj_is_type(obj, &s3lcd_pin_type)) {
        const s3lcd_pin_obj_t *self = MP_OBJ_TO_PTR(obj);
        mp_obj_t fields = mp_obj_new_dict(4);
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_pin_id), mp_obj_new_int(self->pin_id));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_pull), mp_obj_new_int(self->pull));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_key_bind), mp_obj_new_int(self->key_bind));
        mp_obj_dict_store(fields, MP_OBJ_NEW_QSTR(MP_QSTR_mouse_bind), mp_obj_new_int(self->mouse_bind));
        return fields;
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_debug_fields_obj, s3lcd_debug_fields);
#endif

// Identify virtual displays without retaining a list of live Python objects.
static mp_obj_t s3lcd_is_virtual(mp_obj_t obj) {
    if (!mp_obj_is_type(obj, &s3lcd_type)) return mp_const_false;
    s3lcd_obj_t *self = MP_OBJ_TO_PTR(obj);
    return mp_obj_new_bool(self->device != NULL);
}
static MP_DEFINE_CONST_FUN_OBJ_1(s3lcd_is_virtual_obj, s3lcd_is_virtual);

static const mp_rom_map_elem_t s3lcd_module_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_OBJ_NEW_QSTR(MP_QSTR_s3lcd)},
    #if MICROPY_PY_SYS_SETTRACE
    {MP_ROM_QSTR(MP_QSTR__debug_buffer_format), MP_ROM_PTR(&s3lcd_debug_buffer_format_obj)},
    {MP_ROM_QSTR(MP_QSTR__debug_pump), MP_ROM_PTR(&s3lcd_debug_pump_obj)},
    {MP_ROM_QSTR(MP_QSTR__debug_fields), MP_ROM_PTR(&s3lcd_debug_fields_obj)},
    #endif
    {MP_ROM_QSTR(MP_QSTR_color565), (mp_obj_t)&s3lcd_color565_obj},
    {MP_ROM_QSTR(MP_QSTR_map_bitarray_to_rgb565), (mp_obj_t)&s3lcd_map_bits_obj},
    {MP_ROM_QSTR(MP_QSTR_SPI_BUS), MP_ROM_PTR(&s3lcd_spi_bus_type)},
    {MP_ROM_QSTR(MP_QSTR_I80_BUS), MP_ROM_PTR(&s3lcd_i80_bus_type)},
    {MP_ROM_QSTR(MP_QSTR_RGB_BUS), MP_ROM_PTR(&s3lcd_rgb_bus_type)},
    {MP_ROM_QSTR(MP_QSTR_ESPLCD), (mp_obj_t)&s3lcd_type},
    {MP_ROM_QSTR(MP_QSTR_devices), MP_ROM_PTR(&s3lcd_devices_obj)},
    {MP_ROM_QSTR(MP_QSTR__device_config), MP_ROM_PTR(&s3lcd_device_config_obj)},
    {MP_ROM_QSTR(MP_QSTR__is_virtual), MP_ROM_PTR(&s3lcd_is_virtual_obj)},
    {MP_ROM_QSTR(MP_QSTR_device_info), MP_ROM_PTR(&s3lcd_device_info_obj)},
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
    {MP_ROM_QSTR(MP_QSTR_Pin), (mp_obj_t)&s3lcd_pin_type},
    {MP_ROM_QSTR(MP_QSTR_TRANSPARENT), MP_ROM_INT(-1)},
    {MP_ROM_QSTR(MP_QSTR_WRAP), MP_ROM_INT(OPTIONS_WRAP)},
    {MP_ROM_QSTR(MP_QSTR_WRAP_H), MP_ROM_INT(OPTIONS_WRAP_H)},
    {MP_ROM_QSTR(MP_QSTR_WRAP_V), MP_ROM_INT(OPTIONS_WRAP_V)}
};

static MP_DEFINE_CONST_DICT(s3lcd_module_globals, s3lcd_module_globals_table);

const mp_obj_module_t s3lcd_module = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&s3lcd_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR_s3lcd, s3lcd_module);

//
// Pin ioctl implementation
//

mp_uint_t s3lcd_pin_ioctl(mp_obj_t self_in, mp_uint_t request, mp_uint_t arg, int *errcode) {
    s3lcd_pin_obj_t *self = MP_OBJ_TO_PTR(self_in);

    switch (request) {
        case MP_PIN_READ: {
            // Button-only loops may read pins without presenting a new frame.
            if ((self->key_bind || self->mouse_bind) && SDL_WasInit(SDL_INIT_VIDEO)) {
                SDL_PumpEvents();
            }
            bool down = false;
            if (self->key_bind != SDL_SCANCODE_UNKNOWN) {
                int count;
                const Uint8 *state = SDL_GetKeyboardState(&count);
                down = state && (unsigned)self->key_bind < (unsigned)count && state[self->key_bind];
            } else if (self->mouse_bind != 0) {
                Uint32 mouse_state = SDL_GetMouseState(NULL, NULL);
                down = (mouse_state & (1u << (self->mouse_bind - 1))) != 0;
            }
            return self->pull == PIN_PULL_UP ? !down : down;
        }

        case MP_PIN_WRITE:
            return 0;

        default:
            *errcode = MP_EINVAL;
            return -1;
    }
}
