"""
noto_fonts.py
=============

    Writes the names of three Noto fonts centered on the display using the font.
    The fonts were converted from TrueType fonts using the font2bitmap utility.

"""

import time

import s3lcd
import tft_config
import NotoSans_32 as noto_sans
import NotoSerif_32 as noto_serif
import NotoSansMono_32 as noto_mono

from micropython import const

START_ROW = const(16)
DISPLAY_DELAY_MS = const(5000)

FONT_SAMPLES = (
    (noto_sans, "NotoSans", s3lcd.RED),
    (noto_serif, "NotoSerif", s3lcd.GREEN),
    (noto_mono, "NotoSansMono", s3lcd.BLUE),
)


def write_centered(tft, font, text, row, screen_width, color=s3lcd.WHITE):
    """
    Write text centered on the display.

    If the text is wider than the display, start at column 0.
    """

    text_width = tft.write_len(font, text)

    if text_width and text_width < screen_width:
        col = screen_width // 2 - text_width // 2
    else:
        col = 0

    tft.write(font, text, col, row, color)


def main():
    """
    Display the names of the Noto fonts.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()
        tft.fill(s3lcd.BLACK)

        screen_width = tft.width()
        row = START_ROW

        for sample_font, text, color in FONT_SAMPLES:
            write_centered(tft, sample_font, text, row, screen_width, color)
            row += sample_font.HEIGHT

        tft.show()
        time.sleep_ms(DISPLAY_DELAY_MS)

    finally:
        if tft is not None:
            tft.deinit()


main()
