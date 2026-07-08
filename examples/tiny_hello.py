"""
tiny_hello.py
=============

    Writes "Hello!" in random colors at random locations on the display.

"""

import random
import time

import s3lcd
import tft_config
import vga1_8x8 as font

from micropython import const


TEXT = "Hello!"

INTRO_DELAY_MS = const(1000)
RANDOM_TEXT_COUNT = const(128)
ROTATION_COUNT = const(4)

BACKGROUND = s3lcd.BLACK

INTRO_COLORS = (
    s3lcd.RED,
    s3lcd.GREEN,
    s3lcd.BLUE,
)


def random_color():
    """
    Return a random RGB565 color.
    """

    return s3lcd.color565(
        random.getrandbits(8),
        random.getrandbits(8),
        random.getrandbits(8),
    )


def draw_centered_text(tft, text, width, height, fg=s3lcd.WHITE, bg=s3lcd.BLACK):
    """
    Draw text centered on the display.
    """

    text_width = len(text) * font.WIDTH

    x = width // 2 - text_width // 2
    y = height // 2 - font.HEIGHT // 2

    tft.text(font, text, x, y, fg, bg)


def show_intro(tft):
    """
    Show the initial red, green, and blue intro screens.
    """

    width = tft.width()
    height = tft.height()

    for color in INTRO_COLORS:
        tft.fill(color)
        tft.rect(0, 0, width, height, s3lcd.WHITE)
        draw_centered_text(tft, TEXT, width, height, s3lcd.WHITE, color)

        tft.show()
        time.sleep_ms(INTRO_DELAY_MS)


def draw_random_text(tft):
    """
    Draw randomly colored text at random locations for all rotations.
    """

    text_width = len(TEXT) * font.WIDTH

    for rotation in range(ROTATION_COUNT):
        tft.rotation(rotation)
        tft.fill(BACKGROUND)

        width = tft.width()
        height = tft.height()

        max_x = width - text_width
        max_y = height - font.HEIGHT

        for _ in range(RANDOM_TEXT_COUNT):
            tft.text(
                font,
                TEXT,
                random.randint(0, max_x),
                random.randint(0, max_y),
                random_color(),
                random_color(),
            )

            tft.show()


def main():
    """
    Run the display demo.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        random.seed(time.ticks_ms())

        show_intro(tft)

        while True:
            draw_random_text(tft)

    finally:
        if tft is not None:
            tft_config.deinit(tft)


main()