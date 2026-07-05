"""
paint.py
========

    A very simple paint program to demonstrate using the SDL2 mouse events.

"""

# pylint: disable=import-error
from micropython import const
import tft_config
import s3lcd

# pylint: disable=undefined-variable
BLACK = const(0x0000)
BLUE = const(0x001F)
RED = const(0xF800)
GREEN = const(0x07E0)
CYAN = const(0x07FF)
MAGENTA = const(0xF81F)
YELLOW = const(0xFFE0)
WHITE = const(0xFFFF)

# color swatches
COLORS = [BLACK, BLUE, RED, GREEN, CYAN, MAGENTA, YELLOW, WHITE]

tft = tft_config.config(tft_config.WIDE)


def compute_swatches(display_w, display_h, colors):
    """
    Return (count, width, height, y) for swatches based on display size.
    """
    count = len(colors)
    sw_h = max(16, display_h // 8)
    sw_w = max(16, display_w // count)
    sw_y = display_h - sw_h
    return count, sw_w, sw_h, sw_y


def draw_swatches(display, colors, sw_w, sw_h, sw_y):
    """
    Draw the color swatches along the bottom as simple rectangles.
    """
    for idx, c in enumerate(colors):
        x = idx * sw_w
        display.fill_rect(x, sw_y, sw_w, sw_h, c)


def highlight_swatch(display, index, color, sw_w, sw_h, sw_y):
    """
    Highlight the swatch at `index` by drawing a white frame and the color inside.
    """
    x = index * sw_w
    border = max(2, min(sw_w, sw_h) // 8)
    if border * 2 >= sw_w or border * 2 >= sw_h:
        border = 1
    display.fill_rect(x, sw_y, sw_w, sw_h, WHITE)
    display.fill_rect(
        x + border, sw_y + border, sw_w - 2 * border, sw_h - 2 * border, color
    )


def clear_swatch_highlight(display, index, color, sw_w, sw_h, sw_y):
    """
    Clear the highlight by redrawing the swatch in its base color.
    """
    x = index * sw_w
    display.fill_rect(x, sw_y, sw_w, sw_h, color)


def main():
    """
    Interactive paint program: click swatches to change color, drag to draw.
    """

    # initialize display and UI
    tft.init()
    width = tft.width()
    height = tft.height()
    tft.fill(BLACK)

    sw_count, sw_w, sw_h, sw_y = compute_swatches(width, height, COLORS)
    draw_swatches(tft, COLORS, sw_w, sw_h, sw_y)

    current_index = 0
    current_color = COLORS[current_index]
    highlight_swatch(tft, current_index, current_color, sw_w, sw_h, sw_y)
    tft.show()

    drawing = False
    prev_x = 0
    prev_y = 0

    try:
        while True:
            ev = tft.poll_event()
            if not ev:
                continue
            etype = ev[s3lcd.TYPE]
            if etype == s3lcd.SDL_QUIT:
                break

            if etype == s3lcd.SDL_MOUSEBUTTONDOWN:
                x = ev[s3lcd.X]
                y = ev[s3lcd.Y]
                # check if user clicked a swatch
                if y >= sw_y:
                    clear_swatch_highlight(
                        tft, current_index, current_color, sw_w, sw_h, sw_y
                    )
                    current_index = min(sw_count - 1, x // sw_w)
                    current_color = COLORS[current_index]
                    highlight_swatch(
                        tft, current_index, current_color, sw_w, sw_h, sw_y
                    )
                else:
                    drawing = True
                    prev_x, prev_y = x, y

            elif etype == s3lcd.SDL_MOUSEBUTTONUP:
                drawing = False

            elif etype == s3lcd.SDL_MOUSEMOTION and drawing:
                x = ev[s3lcd.X]
                y = ev[s3lcd.Y]
                tft.line(prev_x, prev_y, x, y, current_color)
                prev_x, prev_y = x, y

            tft.show()
    finally:
        tft.deinit()


main()
