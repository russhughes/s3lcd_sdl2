"""
paint.py
========

    A very simple paint program to demonstrate using the SDL2 mouse events.

"""

# pylint: disable=import-error
from micropython import const
import tft_config
import s3lcd

import scripts as font_module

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


def draw_hershey(hershey, text, x, y, color=s3lcd.RED, scale=1.0):
    """Draw `text` using a Hershey font table (module-like or dict-like).
    Behaviour preserved from the original implementation.
    """
    # accept either a module-like object or a dict
    index = hershey.INDEX
    font = getattr(hershey, "FONT")

    idx = memoryview(index)
    f = memoryview(font)

    def u8(buf, off):
        return buf[off] & 0xFF

    def s8(buf, off):
        v = buf[off] & 0xFF
        return v - 256 if v > 127 else v

    pos_x = x
    pos_y = y
    penup = True

    for ch in text:
        c = ord(ch)
        if not (32 <= c <= 127):
            continue

        ii = (c - 32) * 2
        offset = u8(idx, ii) | (u8(idx, ii + 1) << 8)

        length = u8(f, offset)
        offset += 1
        left = int(scale * (s8(f, offset) - 0x52) + 0.5)
        offset += 1
        right = int(scale * (s8(f, offset) - 0x52) + 0.5)
        offset += 1
        width = right - left

        if length:
            from_x = from_y = None
            for i in range(length):
                if u8(f, offset) == 32:  # space marker
                    offset += 2
                    penup = True
                    continue

                vx = int(scale * (s8(f, offset) - 0x52) + 0.5)
                offset += 1
                vy = int(scale * (s8(f, offset) - 0x52) + 0.5)
                offset += 1

                if from_x is None or penup:
                    from_x = pos_x + vx - left
                    from_y = pos_y + vy
                else:
                    to_x = pos_x + vx - left
                    to_y = pos_y + vy
                    tft.line(from_x, from_y, to_x, to_y, color)
                    time.sleep(0.1)  # for demo purposes only
                    tft.show()
                    from_x, from_y = to_x, to_y

                penup = False

        pos_x += width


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

    draw_hershey(font_module, "Hello", 60, 100, s3lcd.RED, 3.0)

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
