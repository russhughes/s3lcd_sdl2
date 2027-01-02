// Desktop-only presentation. The logical RGB565 buffer never contains the scene.
#ifndef S3LCD_DEVICES_H
#define S3LCD_DEVICES_H

typedef struct s3lcd_device {
    const char *name;
    const char *aliases; // NUL-separated strings terminated by an empty string
    const char *board;
    int wide_rotation;
    const char *asset;
    int width, height;
    double width_mm, height_mm;
    int scene_width, scene_height;
    SDL_Rect lcd; // Active pixels only, excluding any center gap.
    int gap_px;
    bool round_panel;
    int corner_radius_px; // Radius in backdrop pixels.
} s3lcd_device_t;

#include "s3lcd_registry.h"

// Distance from the nearest corner arc center outside the inner rectangle.
static double corner_distance_sq(double x, double y, SDL_Rect lcd, double radius) {
    double dx = SDL_max(0.0, radius - SDL_min(x, lcd.w - x));
    double dy = SDL_max(0.0, radius - SDL_min(y, lcd.h - y));
    return dx * dx + dy * dy;
}

// Cut the opening once without changing the logical framebuffer.
static SDL_Texture *round_overlay(SDL_Renderer *renderer, SDL_Surface *source, const s3lcd_device_t *device) {
    SDL_Rect lcd = device->lcd;
    SDL_Surface *overlay = SDL_ConvertSurfaceFormat(source, SDL_PIXELFORMAT_RGBA32, 0);
    if (!overlay) return NULL;
    double radius = device->round_panel ? lcd.w * 0.5 : device->corner_radius_px;
    for (int y = 0; y < lcd.h; ++y) {
        Uint8 *row = (Uint8 *)overlay->pixels + (lcd.y + y) * overlay->pitch;
        for (int x = 0; x < lcd.w; ++x) {
            double distance_sq = corner_distance_sq(x + 0.5, y + 0.5, lcd, radius);
            double coverage = SDL_sqrt(distance_sq) - radius + 0.5;
            row[4 * (lcd.x + x) + 3] = (Uint8)(255 * SDL_clamp(coverage, 0.0, 1.0));
        }
    }
    SDL_SetSurfaceBlendMode(overlay, SDL_BLENDMODE_BLEND);
    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, overlay);
    SDL_FreeSurface(overlay);
    return texture;
}

static SDL_Texture *load_background(SDL_Renderer *renderer, const s3lcd_device_t *device) {
    char *base = SDL_GetBasePath();
    if (!base) return NULL;
    char *path = NULL;
    int length = SDL_asprintf(&path, "%s%s", base, device->asset);
    SDL_free(base);
    if (length < 0 || !path) {
        SDL_OutOfMemory();
        return NULL;
    }
    // SDL_LoadBMP can overwrite the open error with a null-stream error.
    SDL_RWops *stream = SDL_RWFromFile(path, "rb");
    SDL_Surface *surface = stream ? SDL_LoadBMP_RW(stream, 1) : NULL;
    if (!surface) {
        char reason[128];
        SDL_strlcpy(reason, SDL_GetError(), sizeof(reason));
        SDL_SetError("cannot load %s: %s", path, reason);
        SDL_free(path);
        return NULL;
    }
    SDL_free(path);
    SDL_Texture *texture = NULL;
    if (surface->w == device->scene_width && surface->h == device->scene_height) {
        texture = (device->round_panel || device->corner_radius_px) ? round_overlay(renderer, surface, device)
                                      : SDL_CreateTextureFromSurface(renderer, surface);
    } else {
        SDL_SetError("unexpected dimensions for %s", device->asset);
    }
    SDL_FreeSurface(surface);
    return texture;
}

// Fit both layers with one uniform scale. Compute the LCD edges separately
// so resizing and high DPI rounding agree with input hit testing.
static bool device_layout(SDL_Renderer *renderer, const s3lcd_device_t *device,
    SDL_Rect *scene, SDL_Rect *panel, int *gap, int *width, int *height) {
    if (SDL_GetRendererOutputSize(renderer, width, height) < 0 || *width <= 0 || *height <= 0) {
        return false;
    }
    double scale = MIN((double)*width / device->scene_width, (double)*height / device->scene_height);
    scene->w = (int)(device->scene_width * scale + 0.5);
    scene->h = (int)(device->scene_height * scale + 0.5);
    scene->x = (*width - scene->w) / 2;
    scene->y = (*height - scene->h) / 2;
    const SDL_Rect *lcd = &device->lcd;
    panel->x = scene->x + (int)(lcd->x * scale + 0.5);
    panel->y = scene->y + (int)(lcd->y * scale + 0.5);
    panel->w = scene->x + (int)((lcd->x + lcd->w) * scale + 0.5) - panel->x;
    panel->h = scene->y + (int)((lcd->y + lcd->h) * scale + 0.5) - panel->y;
    // Round the extent once near native size. Independent edge rounding
    // can otherwise drop a pixel even when the requested ratio is 1:1.
    if (SDL_fabs(lcd->w * scale - device->width) < 0.5 &&
        SDL_fabs(lcd->h * scale - device->height) < 0.5) {
        panel->w = device->width;
        panel->h = device->height;
    }
    *gap = (int)(device->gap_px * scale + 0.5);
    if (device->gap_px) {
        // Even widths keep box filtering from averaging across the seam.
        panel->w = 2 * (int)(lcd->w * scale * 0.5 + 0.5);
    }
    return panel->w > 0 && panel->h > 0;
}

typedef enum {
    DEVICE_FILTER_AUTO, DEVICE_FILTER_NEAREST, DEVICE_FILTER_LINEAR, DEVICE_FILTER_AREA
} device_filter_t;

// Shared by show, save and debug repaint. No pointers into the Python heap.
typedef struct device_view {
    device_filter_t filter;
    SDL_Texture *reduced;
    SDL_Texture *halves[2];
    int width, height;
    bool dirty;
    uint16_t pixels[];
} device_view_t;

// Exact box coverage in integer units. Each destination footprint spans
// sw by sh units, and each RGB565 input pixel spans dw by dh units.
static void reduce_panel(const uint16_t *source, int sw, int sh, void *pixels,
    int pitch, int dw, int dh) {
    uint32_t total = sw * sh;
    for (int y = 0; y < dh; ++y) {
        uint16_t *out = (uint16_t *)((uint8_t *)pixels + y * pitch);
        int top = y * sh, bottom = top + sh;
        for (int x = 0; x < dw; ++x) {
            int left = x * sw, right = left + sw;
            uint32_t red = 0, green = 0, blue = 0;
            for (int sy = top / dh; sy * dh < bottom; ++sy) {
                int rows = MIN(bottom, (sy + 1) * dh) - MAX(top, sy * dh);
                for (int sx = left / dw; sx * dw < right; ++sx) {
                    int cols = MIN(right, (sx + 1) * dw) - MAX(left, sx * dw);
                    uint32_t weight = rows * cols;
                    uint16_t color = source[sy * sw + sx];
                    red += (color >> 11) * weight;
                    green += ((color >> 5) & 63) * weight;
                    blue += (color & 31) * weight;
                }
            }
            out[x] = (((red + total / 2) / total) << 11)
                | (((green + total / 2) / total) << 5) | ((blue + total / 2) / total);
        }
    }
}

static SDL_Texture *panel_texture(SDL_Renderer *renderer, SDL_Texture *original,
    device_view_t *view, const s3lcd_device_t *device, const SDL_Rect *panel) {
    int sw = device->width, sh = device->height;
    int dw = panel->w, dh = panel->h;
    bool shrink = dw < sw || dh < sh;
    bool average = shrink && (view->filter == DEVICE_FILTER_AUTO || view->filter == DEVICE_FILTER_AREA);
    if (!average) {
        bool linear = view->filter == DEVICE_FILTER_LINEAR ||
            (view->filter == DEVICE_FILTER_AUTO && (dw % sw || dh % sh));
        if (SDL_SetTextureScaleMode(original, linear ? SDL_ScaleModeLinear : SDL_ScaleModeNearest) < 0) {
            return NULL;
        }
        return original;
    }
    if (!view->reduced || dw != view->width || dh != view->height) {
        if (view->reduced) SDL_DestroyTexture(view->reduced);
        view->reduced = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565,
            SDL_TEXTUREACCESS_STREAMING, dw, dh);
        if (!view->reduced) return NULL;
        view->width = dw;
        view->height = dh;
        view->dirty = true;
    }
    if (view->dirty) {
        void *pixels;
        int pitch;
        if (SDL_LockTexture(view->reduced, NULL, &pixels, &pitch) < 0) return NULL;
        reduce_panel(view->pixels, sw, sh, pixels, pitch, dw, dh);
        SDL_UnlockTexture(view->reduced);
        view->dirty = false;
    }
    return view->reduced;
}

static int draw_window(SDL_Renderer *renderer, SDL_Texture *texture,
    const s3lcd_device_t *device, SDL_Texture *background, device_view_t *view) {
    if (!device) return SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_Rect scene, panel;
    int width, height, gap;
    if (!device_layout(renderer, device, &scene, &panel, &gap, &width, &height)) return 0;
    texture = panel_texture(renderer, texture, view, device, &panel);
    if (!texture) return -1;
    if (SDL_RenderClear(renderer) < 0) return -1;
    if (device->round_panel || device->corner_radius_px) {
        if (SDL_RenderCopy(renderer, texture, NULL, &panel) < 0) return -1;
        return SDL_RenderCopy(renderer, background, NULL, &scene);
    }
    if (SDL_RenderCopy(renderer, background, NULL, &scene) < 0) return -1;
    if (!device->gap_px) return SDL_RenderCopy(renderer, texture, NULL, &panel);

    panel.w /= 2;
    if (texture == view->reduced) {
        // Already resampled to the exact output size, with an even width.
        SDL_Rect src = {0, 0, panel.w, panel.h};
        if (SDL_RenderCopy(renderer, texture, &src, &panel) < 0) return -1;
        src.x += panel.w;
        panel.x += panel.w + gap;
        return SDL_RenderCopy(renderer, texture, &src, &panel);
    }

    // Separate textures prevent linear filtering across the panel boundary
    // and avoid scaled source subrectangles on SDL's software renderer.
    SDL_ScaleMode mode;
    if (SDL_GetTextureScaleMode(texture, &mode) < 0) return -1;
    int half = device->width / 2;
    for (int side = 0; side < 2; ++side) {
        if (!view->halves[side]) {
            view->halves[side] = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565,
                SDL_TEXTUREACCESS_STREAMING, half, device->height);
        }
        SDL_Texture *part = view->halves[side];
        if (!part || SDL_SetTextureScaleMode(part, mode) < 0 ||
            SDL_UpdateTexture(part, NULL, view->pixels + side * half, device->width * 2) < 0 ||
            SDL_RenderCopy(renderer, part, NULL, &panel) < 0) return -1;
        panel.x += panel.w + gap;
    }
    return 0;
}

static void device_mouse(s3lcd_obj_t *self, int *x, int *y, int *dx, int *dy) {
    SDL_Rect scene, panel;
    int width, height, gap, window_w, window_h;
    if (!self->win || !device_layout(self->renderer, self->device, &scene, &panel, &gap, &width, &height)) {
        *x = *y = -1;
        if (dx) *dx = *dy = 0;
        return;
    }
    SDL_GetWindowSize(self->win, &window_w, &window_h);
    double sx = (double)width / MAX(1, window_w);
    double sy = (double)height / MAX(1, window_h);
    double px = *x * sx - panel.x, py = *y * sy - panel.y;
    if (dx) {
        *dx = (int)(*dx * sx * self->width / panel.w);
        *dy = (int)(*dy * sy * self->height / panel.h);
    }
    if (self->device->round_panel || self->device->corner_radius_px) {
        SDL_Rect lcd = self->device->lcd;
        double radius = self->device->round_panel ? lcd.w * 0.5 : self->device->corner_radius_px;
        double u = (px + 0.5) * lcd.w / panel.w;
        double v = (py + 0.5) * lcd.h / panel.h;
        if (corner_distance_sq(u, v, lcd, radius) > radius * radius) {
            *x = *y = -1;
            if (dx) *dx = *dy = 0;
            return;
        }
    }
    if (gap && px >= panel.w / 2) {
        if (px < panel.w / 2 + gap) {
            *x = *y = -1;
            if (dx) *dx = *dy = 0;
            return;
        }
        px -= gap;
    }
    if (px < 0 || py < 0 || px >= panel.w || py >= panel.h) {
        *x = *y = -1;
        return;
    }
    *x = (int)(px * self->width / panel.w);
    *y = (int)(py * self->height / panel.h);
}
#endif
