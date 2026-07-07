"""
png_write.py
============

    Write "Hello!" in the center of the display and save the framebuffer
    to a PNG file.

"""

import s3lcd
import tft_config
import vga1_8x8 as small
import vga2_bold_16x32 as big


# Change directory to the one containing this file so we can import
# modules and read files living next to this one.
tft_config.cd_to_path(__file__)


def center(tft, using_font, text, fg=s3lcd.WHITE, bg=s3lcd.BLACK):
    """
    Center the given text on the display.
    """

    length = 1 if isinstance(text, int) else len(text)

    width = length * using_font.WIDTH
    height = using_font.HEIGHT

    col = tft.width() // 2 - width // 2
    row = tft.height() // 2 - height // 2

    tft.text(using_font, text, col, row, fg, bg)

    return col, row, width, height


def main():
    """
    Write centered text to the display and save it as a PNG file.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        font = small if tft.height() < 96 else big

        tft.fill(s3lcd.RED)
        tft.rect(0, 0, tft.width(), tft.height(), s3lcd.WHITE)

        x, y, w, h = center(tft, font, b"\xAEHello\xAF", s3lcd.WHITE, s3lcd.RED)

        tft.show()
        tft.png_write("hello.png", x + 1, y, w, h)

    finally:
        if tft is not None:
            tft_config.deinit(tft)


main()
