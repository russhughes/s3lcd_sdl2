"""
mono_fonts.py
=============

    Test the monofont2bitmap converter and bitmap method.

    This is the older method of converting monospaced fonts to bitmaps.
    See the newer method in prop_fonts/chango.py that works with
    monospaced and proportional fonts using the write method.

"""

import time

import s3lcd
import tft_config


# Change directory to the one containing this file so we can import
# modules and read files living next to this one.
tft_config.cd_to_path(__file__)

import inconsolata_16 as font_16
import inconsolata_32 as font_32
import inconsolata_64 as font_64


def display_font(tft, font, fast):
    """
    Display all characters from a monospaced bitmap font.
    """

    tft.fill(s3lcd.BLUE)

    column = 0
    row = 0

    for index, _ in enumerate(font.MAP):
        tft.bitmap(font, column, row, index)
        tft.show()

        column += font.WIDTH

        if column >= tft.width() - font.WIDTH:
            row += font.HEIGHT
            column = 0

            if row > tft.height() - font.HEIGHT:
                row = 0
                tft.fill(s3lcd.BLUE)

        if not fast:
            time.sleep(0.05)


def main():
    """
    Display the Inconsolata test fonts, alternating slow and fast modes.
    """

    tft = None
    fast = False

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        while True:
            for font in (font_16, font_32, font_64):
                display_font(tft, font, fast)

            fast = not fast

    finally:
        if tft is not None:
            tft.deinit()


main()
