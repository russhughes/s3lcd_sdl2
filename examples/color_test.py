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


def center(tft, text, fg=s3lcd.WHITE, bg=s3lcd.BLACK):
    """
    Center the given text on the display.
    """

    text_width = len(text) * font.WIDTH
    x = tft.width() // 2 - text_width // 2
    y = tft.height() // 2 - font.HEIGHT // 2

    tft.text(font, text, x, y, fg, bg)


def main():
    """
    Fill the display with each test color and draw its name centered.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        for name, background in (
            ("Red", s3lcd.RED),
            ("Green", s3lcd.GREEN),
            ("Blue", s3lcd.BLUE),
            ("Cyan", s3lcd.CYAN),
            ("Magenta", s3lcd.MAGENTA),
            ("Yellow", s3lcd.YELLOW),
            ("White", s3lcd.WHITE),
            ("Black", s3lcd.BLACK),
        ):
            text_color = (
                s3lcd.BLACK
                if background in (s3lcd.WHITE, s3lcd.YELLOW)
                else s3lcd.WHITE
            )

            tft.fill(background)
            tft.rect(0, 0, tft.width(), tft.height(), text_color)

            center(tft, name, text_color, background)

            tft.show()
            time.sleep(2)

    finally:
        if tft is not None:
            tft.deinit()


main()
