"""
draw.py
=======

    Decode and draw text using lines from a Hershey font module.

"""

import time

import s3lcd
import tft_config

import scripts

from micropython import const

# Hershey font data is encoded as signed bytes with an offset of 0x52.
OFFSET_BASE = const(0x52)

DRAW_DELAY_MS = const(100)
FINAL_DELAY_MS = const(5000)


def _u8(buf, offset):
    """
    Return unsigned byte at offset.
    """

    return buf[offset] & 0xFF


def _u16(buf, offset):
    """
    Return unsigned 16-bit little-endian value at offset.
    """

    return _u8(buf, offset) | (_u8(buf, offset + 1) << 8)


def _s8(buf, offset):
    """
    Return signed byte at offset.
    """

    value = buf[offset] & 0xFF

    if value > 127:
        return value - 256

    return value


def scaled(value, scale):
    """
    Scale a Hershey coordinate and round to the nearest integer.
    """

    return int(scale * value + 0.5)


def draw_hershey(tft, font, text, x, y, color=s3lcd.RED, scale=1.0):
    """
    Draw text using a Hershey vector font.

    The display is updated after each line segment so the drawing process
    is visible.
    """

    index = font.INDEX
    font_data = font.FONT

    first = font.FIRST
    last = font.LAST

    pos_x = int(x)
    pos_y = int(y)

    for ch in str(text):
        code = ord(ch)

        if code < first or code > last:
            continue

        offset = _u16(index, (code - first) * 2)

        length = _u8(font_data, offset)
        left = scaled(_s8(font_data, offset + 1) - OFFSET_BASE, scale)
        right = scaled(_s8(font_data, offset + 2) - OFFSET_BASE, scale)
        width = right - left

        offset += 3

        if length:
            last_x = None
            last_y = None
            pen_up = True

            for _ in range(length):
                if _u8(font_data, offset) == 32:
                    offset += 2
                    pen_up = True
                    continue

                vx = scaled(_s8(font_data, offset) - OFFSET_BASE, scale)
                vy = scaled(_s8(font_data, offset + 1) - OFFSET_BASE, scale)
                offset += 2

                to_x = pos_x + vx - left
                to_y = pos_y + vy

                if last_x is not None and not pen_up:
                    tft.line(last_x, last_y, to_x, to_y, color)
                    tft.show()
                    time.sleep_ms(DRAW_DELAY_MS)

                last_x = to_x
                last_y = to_y
                pen_up = False

        pos_x += width


def main():
    """
    Initialize the display and draw text using a Hershey font.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()
        tft.fill(s3lcd.BLACK)

        draw_hershey(
            tft,
            scripts,
            "Hello",
            60,
            100,
            s3lcd.RED,
            3.0,
        )

        time.sleep_ms(FINAL_DELAY_MS)

    finally:
        if tft is not None:
            tft.deinit()


main()
