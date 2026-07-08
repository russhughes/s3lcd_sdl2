"""
hello.py
========

    Writes "Hello!" in random colors at random locations on the display.

"""

import random
import time

import s3lcd
import tft_config
import vga1_8x8 as small
import vga2_bold_16x32 as big

from micropython import const

INTRO_DELAY_MS = const(1000)
TEXT_COUNT = const(50)

COLOR_WHEEL_STEP = const(43)
COLOR_WHEEL_SIZE = const(255)

ROTATION_COUNT = const(4)

BACKGROUND = s3lcd.BLACK
INTRO_COLORS = (
    s3lcd.RED,
    s3lcd.GREEN,
    s3lcd.BLUE,
)


def complementary_color(color565):
    """
    Return the RGB565 complement of color565.
    """

    return (~color565) & 0xFFFF


def color_wheel(position):
    """
    Return an RGB565 color from a color-wheel position.
    """

    position %= COLOR_WHEEL_SIZE

    if position < 85:
        return s3lcd.color565(255 - position * 3, 0, position * 3)

    if position < 170:
        position -= 85
        return s3lcd.color565(0, position * 3, 255 - position * 3)

    position -= 170

    return s3lcd.color565(position * 3, 255 - position * 3, 0)


def draw_centered_text(tft, using_font, text, width, height, fg, bg):
    """
    Draw text centered on the display.
    """

    text_width = len(text) * using_font.WIDTH
    x = width // 2 - text_width // 2
    y = height // 2 - using_font.HEIGHT // 2

    tft.text(using_font, text, x, y, fg, bg)


def show_intro(tft, using_font):
    """
    Show the initial full-screen color test.
    """

    width = tft.width()
    height = tft.height()

    for color in INTRO_COLORS:
        border = complementary_color(color)

        tft.fill(color)
        tft.rect(0, 0, width, height, border)

        draw_centered_text(
            tft,
            using_font,
            "Hello",
            width,
            height,
            s3lcd.WHITE,
            color,
        )

        tft.show()
        time.sleep_ms(INTRO_DELAY_MS)


def draw_random_hellos(tft, using_font, wheel):
    """
    Draw random Hello! text for all display rotations.

    Return the updated color-wheel position.
    """

    for rotation in range(ROTATION_COUNT):
        tft.rotation(rotation)
        tft.fill(BACKGROUND)

        width = tft.width()
        height = tft.height()

        max_x = width - len("Hello!") * using_font.WIDTH
        max_y = height - using_font.HEIGHT

        for index in range(TEXT_COUNT):
            wheel = (wheel + COLOR_WHEEL_STEP) % COLOR_WHEEL_SIZE

            # Preserve the original fade-in behavior, but clamp to valid alpha.
            opacity = index * 255 // 10
            if opacity > 255:
                opacity = 255

            tft.text(
                using_font,
                "Hello!",
                random.randint(0, max_x),
                random.randint(0, max_y),
                color_wheel(wheel),
                s3lcd.TRANSPARENT,
                opacity,
            )

            tft.show()

    return wheel


def main():
    """
    Run the display demo.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        random.seed(time.ticks_ms())

        using_font = small if tft.height() < 96 else big

        show_intro(tft, using_font)

        wheel = 0

        while True:
            wheel = draw_random_hellos(tft, using_font, wheel)

    finally:
        if tft is not None:
            tft_config.deinit(tft)


main()
