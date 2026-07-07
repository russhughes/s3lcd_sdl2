"""
chango.py
=========

    Proportional font test for font2bitmap converter.

"""

import gc
import time

import s3lcd
import tft_config

# Change directory to the one containing this file so we can import
# modules and read files living next to this one.
tft_config.cd_to_path(__file__)

# Large fonts take a lot of memory, they should be frozen in the
# firmware or cross-compiled using the mpy-cross compiler.
import chango_16 as font_16
import chango_32 as font_32
import chango_64 as font_64

gc.collect()


def display_font(tft, font):
    """
    Display all characters from a proportional font.
    """

    tft.fill(s3lcd.BLUE)

    column = 0
    row = 0

    for char in font.MAP:
        width = tft.write_len(font, char)

        # Move to the next line if the character will not fit.
        if column + width > tft.width():
            row += font.HEIGHT
            column = 0

            # Clear the screen if the next line will not fit.
            if row + font.HEIGHT > tft.height():
                time.sleep(1)
                tft.fill(s3lcd.BLUE)
                row = 0

        tft.write(
            font,
            char,
            column,
            row,
            s3lcd.WHITE,
            s3lcd.BLUE,
        )

        tft.show()
        column += width


def main():
    """
    Display the Chango test fonts.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()
        tft.fill(s3lcd.BLUE)

        for font in (font_16, font_32, font_64):
            display_font(tft, font)
            time.sleep(1)

    finally:
        if tft is not None:
            tft.deinit()


main()
