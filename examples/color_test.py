"""
color_test.py
=============

    Demonstrate the use of the fill and rect methods to fill the display with
    different colors and draw rectangles with different colors.

"""

import time

import s3lcd
import tft_config
import vga1_bold_16x32 as font

from micropython import const

DELAY_MS = const(2000)

TEST_COLORS = (
    ("Red", s3lcd.RED, s3lcd.WHITE),
    ("Green", s3lcd.GREEN, s3lcd.WHITE),
    ("Blue", s3lcd.BLUE, s3lcd.WHITE),
    ("Cyan", s3lcd.CYAN, s3lcd.WHITE),
    ("Magenta", s3lcd.MAGENTA, s3lcd.WHITE),
    ("Yellow", s3lcd.YELLOW, s3lcd.BLACK),
    ("White", s3lcd.WHITE, s3lcd.BLACK),
    ("Black", s3lcd.BLACK, s3lcd.WHITE),
)


def draw_centered_text(tft, text, width, height, fg, bg):
    """
    Draw text centered on the display.
    """

    x = width // 2 - len(text) * font.WIDTH // 2
    y = height // 2 - font.HEIGHT // 2

    tft.text(font, text, x, y, fg, bg)


def show_color(tft, name, background, text_color, width, height):
    """
    Fill the display with one color and draw its name centered.
    """

    tft.fill(background)
    tft.rect(0, 0, width, height, text_color)

    draw_centered_text(tft, name, width, height, text_color, background)

    tft.show()
    time.sleep_ms(DELAY_MS)


def main():
    """
    Fill the display with each test color and draw its name centered.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        width = tft.width()
        height = tft.height()

        for name, background, text_color in TEST_COLORS:
            show_color(tft, name, background, text_color, width, height)

    finally:
        if tft is not None:
            tft.deinit()


main()
