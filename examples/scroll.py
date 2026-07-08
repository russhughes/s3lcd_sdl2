"""
scroll.py
=========

    Smoothly scroll all characters of a font up the display.

    Font heights should divide cleanly into the scroll step for smooth output.
"""

import time

import s3lcd
import tft_config
import vga1_8x8 as small
import vga1_bold_16x32 as big

from micropython import const


FRAME_TIME = const(16)
SCROLL_STEP = const(2)

BACKGROUND = s3lcd.BLACK

COLORS = (
    s3lcd.RED,
    s3lcd.GREEN,
    s3lcd.BLUE,
    s3lcd.CYAN,
    s3lcd.MAGENTA,
    s3lcd.YELLOW,
    s3lcd.WHITE,
)


def next_color(index):
    """
    Return the next color and updated color index.
    """

    color = COLORS[index]

    index += 1
    if index >= len(COLORS):
        index = 0

    return color, index


def draw_character_line(tft, font, character, width, line, foreground, background):
    """
    Draw one character information line at the bottom of the display.
    """

    tft.text(
        font,
        f"x{character:02x}",
        16,
        line,
        foreground,
        background,
    )

    tft.text(
        font,
        character,
        width - font.WIDTH * 2,
        line,
        foreground,
        background,
    )


def scroll_one_line(tft, font_height):
    """
    Scroll the display up by one text line.
    """

    for _ in range(font_height // SCROLL_STEP):
        tft.scroll(0, -SCROLL_STEP)
        time.sleep_ms(tft.show(FRAME_TIME))


def main():
    """
    Scroll all font characters up the display.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        width = tft.width()
        height = tft.height()

        font = small if width < 96 else big
        line = height - font.HEIGHT

        color_index = 0
        foreground, color_index = next_color(color_index)

        tft.fill(BACKGROUND)
        tft.show()

        while True:
            for character in range(font.FIRST, font.LAST + 1):
                draw_character_line(
                    tft,
                    font,
                    character,
                    width,
                    line,
                    foreground,
                    BACKGROUND,
                )

                foreground, color_index = next_color(color_index)

                scroll_one_line(tft, font.HEIGHT)

    finally:
        if tft is not None:
            tft.deinit()


main()