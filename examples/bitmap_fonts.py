"""
fonts.py
========

    Cycles through all characters of four bitmap fonts on the display.

"""

import time

import s3lcd
import tft_config
import vga1_8x8 as font1
import vga1_8x16 as font2
import vga1_bold_16x16 as font3
import vga1_bold_16x32 as font4

BACKGROUND = s3lcd.BLUE
FOREGROUND = s3lcd.WHITE

PAUSE_MS = 3000

FONTS = (
    font1,
    font2,
    font3,
    font4,
)


def draw_font(tft, font, display_width, display_height):
    """
    Draw all characters in one font, wrapping across the display.
    """

    tft.fill(BACKGROUND)

    x = 0
    y = 0

    max_x = display_width - font.WIDTH
    max_y = display_height - font.HEIGHT

    for char in range(font.FIRST, font.LAST):
        tft.text(font, chr(char), x, y, FOREGROUND, BACKGROUND)
        tft.show()

        x += font.WIDTH

        if x > max_x:
            x = 0
            y += font.HEIGHT

            if y > max_y:
                time.sleep_ms(PAUSE_MS)
                tft.fill(BACKGROUND)
                x = 0
                y = 0

    time.sleep_ms(PAUSE_MS)


def main():
    """
    Cycle through the configured bitmap fonts.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        display_width = tft.width()
        display_height = tft.height()

        while True:
            for font in FONTS:
                draw_font(tft, font, display_width, display_height)

    finally:
        if tft is not None:
            tft.deinit()


main()
