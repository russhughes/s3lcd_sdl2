
#ifndef __S3LCD_H__
#define __S3LCD_H__


#ifdef NO_QSTR

typedef struct SDL_Window SDL_Window;
typedef struct SDL_Renderer SDL_Renderer;

#else

#include <SDL.h>

#endif

#include "mpfile.h"

// color565 color bitmasks
#define COLOR565_R (0xf800)
#define COLOR565_G (0x07e0)
#define COLOR565_B (0x001f)

//
// Default Values for T-Display-S3 170x320 ST7796
//

#define TFT_WIDTH 170
#define TFT_HEIGHT 320
#define TFT_MAX_TRANSFER (TFT_WIDTH * TFT_HEIGHT * sizeof(uint16_t))

#define TFT_POWER GPIO_NUM_15
#define TFT_RST GPIO_NUM_5
#define TFT_CS GPIO_NUM_6
#define TFT_DC GPIO_NUM_7
#define TFT_BL GPIO_NUM_38
#define TFT_WR GPIO_NUM_8
#define TFT_RD GPIO_NUM_9
#define TFT_D0 GPIO_NUM_39
#define TFT_D1 GPIO_NUM_40
#define TFT_D2 GPIO_NUM_41
#define TFT_D3 GPIO_NUM_42
#define TFT_D4 GPIO_NUM_45
#define TFT_D5 GPIO_NUM_46
#define TFT_D6 GPIO_NUM_47
#define TFT_D7 GPIO_NUM_48

// ST7796 Commands
#define ST7796_VSCRDEF 0x33
#define ST7796_VSCSAD  0x37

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

// scroll directions
#define SCROLL_UP 0
#define SCROLL_DOWN 1
#define SCROLL_LEFT 2
#define SCROLL_RIGHT 3

typedef struct _Point {
    mp_float_t x;
    mp_float_t y;
} Point;

typedef struct _Polygon {
    int length;
    Point *points;
} Polygon;


typedef struct _s3lcd_rotation_t {
    uint16_t width;                                 // width of the display in this rotation
    uint16_t height;                                // height of the display in this rotation
    uint16_t x_gap;                                 // gap on x axis, in pixels
    uint16_t y_gap;                                 // gap on y axis, in pixels
    bool swap_xy;                                   // set MADCTL_MV bit 0x20
    bool mirror_x;                                  // set MADCTL MX bit 0x40
    bool mirror_y;                                  // set MADCTL MY bit 0x80
} s3lcd_rotation_t;

typedef struct _s3lcd_obj_t {
    mp_obj_base_t base;

    uint16_t width;
    uint16_t height;
    uint32_t x;
    uint32_t y;
    uint8_t x_scale;
    uint8_t y_scale;
    const char *title;
    int window_flags;
    int render_flags;
    uint8_t options;

    SDL_Window *win;
    SDL_GameController *pad;
    bool input, scan, closed;
    mp_obj_t pixels, title_obj;
    uint16_t top, rows, offset;
    SDL_Renderer *renderer;
    SDL_Texture *texture;                           // persistent texture for display (created once)

    mp_file_t *fp;                                  // file object
    size_t frame_buffer_size;                       // frame buffer size in bytes
    uint16_t *frame_buffer;                         // frame buffer
    uint16_t dma_rows;                              // dma transfer buffer height in rows
    uint16_t *dma_buffer;                           // dma transfer buffer
    size_t dma_buffer_size;                         // dma transfer buffer size in bytes
    uint16_t *work_buffer;                          // work frame buffer
    void *work;                                     // work buffer for jpg & png decoding
    uint8_t *scanline_ringbuf;                      // png scanline_ringbuf
    uint8_t *palette;                               // png palette
    uint8_t *trans_palette;                         // png trans_palette
    uint8_t *gamma_table;                           // png gamma_table
    uint8_t rotation;                               // current rotation
    s3lcd_rotation_t *rotations;                    // list of rotation tuples
    mp_obj_t custom_init;                           // custom init sequence
    uint8_t rotations_len;                          // number of rotations

    bool swap_color_bytes;                          // swap color bytes (SPI only, I80 is builtin)
    bool auto_poll_events;                          // automatically poll for SDL_QUIT events in show()

    uint32_t screen_shot_counter;                   // last frame number
    uint32_t last_show_ms;                          // last time show was called in ms
} s3lcd_obj_t;

mp_obj_t s3lcd_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args);

extern void draw_pixel(s3lcd_obj_t *self, int16_t x, int16_t y, uint16_t color, uint8_t alpha);
extern void fast_hline(s3lcd_obj_t *self, int16_t x, int16_t y, int16_t w, uint16_t color, uint8_t alpha);

// Custom Virtual Pin Object
typedef struct _mp_sdl_pin_obj_t {
    mp_obj_base_t base;
    int pin_id;             // Track which virtual pin this is (e.g., Pin 0, Pin 1)
    SDL_Scancode key_bind;  // The keyboard key tied to this pin
    int mouse_bind;         // Alternatively, a mouse button (e.g., SDL_BUTTON_LEFT)
    int pull;               // Pull configuration: 0 = none, 3 = PULL_UP, 4 = PULL_DOWN
} mp_sdl_pin_obj_t;

// Bind the ioctl function to the MicroPython Pin Protocol
extern const mp_pin_p_t sdl_pin_p;

#endif // __S3LCD_H__
