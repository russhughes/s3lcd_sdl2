#ifndef S3LCD_H
#define S3LCD_H

#ifdef NO_QSTR

typedef struct SDL_Window SDL_Window;
typedef struct SDL_Renderer SDL_Renderer;

#else

#include <SDL.h>

#endif

// Color definitions
#define BLACK   0x0000
#define BLUE    0x001F
#define RED     0xF800
#define GREEN   0x07E0
#define CYAN    0x07FF
#define MAGENTA 0xF81F
#define YELLOW  0xFFE0
#define WHITE   0xFFFF

// driver options
#define OPTIONS_WRAP_V 0x01
#define OPTIONS_WRAP_H 0x02
#define OPTIONS_WRAP   0x03

typedef struct _Point {
    mp_float_t x, y;
} Point;

typedef struct _Polygon {
    int length;
    Point *points;
} Polygon;

typedef struct {
    uint16_t width, height;
} s3lcd_rotation_t;

typedef struct _s3lcd_obj_t {
    mp_obj_base_t base;

    uint16_t width;
    uint16_t height;
    s3lcd_rotation_t *rotations;
    uint8_t rotation_count;
    uint32_t x;
    uint32_t y;
    uint8_t x_scale;
    uint8_t y_scale;
    const char *title;
    int window_flags;
    int render_flags;
    uint8_t options;

    const struct s3lcd_device *device;
    struct device_view *view;
    uint8_t filter;
    bool pixel_scale;
    double startup_scale;
    double dpi_override;
    SDL_Texture *background;
    SDL_Window *win;
    SDL_GameController *pad;
    bool input, scan, closed;
    bool inversion_mode, idle_mode;
    bool pipeline_active, rgb_bus, software_rotation, dual_cs;
    uint16_t dma_rows;
    uint8_t dma_buffer_count;                       // emulated SPI/I80 staging count
    mp_obj_t pixels, title_obj;
    uint16_t top, rows, offset;
    SDL_Renderer *renderer;
    SDL_Texture *texture;                           // persistent texture for display (created once)

    size_t frame_buffer_size_bytes;                 // frame buffer size in bytes
    uint16_t *frame_buffer;                         // frame buffer
    uint8_t rotation;                               // current rotation
    bool auto_poll_events;                          // automatically poll for SDL_QUIT events in show()

    uint32_t screen_shot_counter;                   // last frame number
    uint32_t last_show_ms;                          // frame timing reference including requested delay
} s3lcd_obj_t;

mp_obj_t s3lcd_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args);

extern void draw_pixel(s3lcd_obj_t *self, int16_t x, int16_t y, uint16_t color, uint8_t alpha);
extern void fast_hline(s3lcd_obj_t *self, int16_t x, int16_t y, int16_t w, uint16_t color, uint8_t alpha);
extern void s3lcd_draw_pixel(s3lcd_obj_t *self, int64_t x, int64_t y, uint16_t color, uint8_t alpha);
extern void s3lcd_fast_hline(s3lcd_obj_t *self, int64_t x, int64_t y, int64_t w, uint16_t color, uint8_t alpha);

// Custom Virtual Pin Object
typedef struct _mp_sdl_pin_obj_t {
    mp_obj_base_t base;
    int pin_id;             // Track which virtual pin this is (e.g., Pin 0, Pin 1)
    SDL_Scancode key_bind;  // The keyboard key tied to this pin
    int mouse_bind;         // Alternatively, a mouse button (e.g., SDL_BUTTON_LEFT)
    int pull;               // Pull configuration: 0 = none, 1 = PULL_UP, 2 = PULL_DOWN
} s3lcd_pin_obj_t;

// Legacy pin type and protocol for native modules.
typedef s3lcd_pin_obj_t mp_sdl_pin_obj_t;
extern const mp_pin_p_t sdl_pin_p;
extern const mp_pin_p_t s3lcd_pin_protocol;

#endif // S3LCD_H
