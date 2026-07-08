"""
feathers.py
===========

    Smoothly scroll rainbow-colored mirrored random curves across the display.

"""

import math
import random
import time

import s3lcd
import tft_config

from micropython import const


FRAME_TIME = const(16)

MIN_INTERVAL = const(10)
MAX_INTERVAL = const(100)

MIN_SEGMENTS = const(5)
MAX_SEGMENTS = const(10)

COLOR_WHEEL_SIZE = const(256)


def between(left, right, along):
    """
    Return a cosine-smoothed point between left and right.
    """

    distance = (1 - math.cos(along * math.pi)) / 2

    return left * (1 - distance) + right * distance


def color_wheel(position):
    """
    Return an RGB565 color from a color-wheel position.
    """

    position = (255 - position) % 255

    if position < 85:
        return s3lcd.color565(255 - position * 3, 0, position * 3)

    if position < 170:
        position -= 85
        return s3lcd.color565(0, position * 3, 255 - position * 3)

    position -= 170

    return s3lcd.color565(position * 3, 255 - position * 3, 0)


def create_x_offsets(width, segment_count):
    """
    Create evenly spaced x offsets for the current curve.
    """

    spacing = width // segment_count

    return tuple(
        x * spacing - spacing + 1
        for x in range(1, segment_count + 1)
    )


def new_curve(width, half_height, current_y):
    """
    Create a new curve target and timing interval.
    """

    interval = random.randint(MIN_INTERVAL, MAX_INTERVAL)
    segment_count = random.randint(MIN_SEGMENTS, MAX_SEGMENTS)

    return (
        current_y,
        random.randint(0, half_height),
        interval,
        1 / interval,
        create_x_offsets(width, segment_count),
    )


def draw_points(tft, x_offsets, width, half_height, y, color):
    """
    Draw mirrored curve points.
    """

    upper_y = half_height - y
    lower_y = half_height + y

    for x_offset in x_offsets:
        x = x_offset % width

        tft.pixel(x, lower_y, color)
        tft.pixel(x, upper_y, color)


def main():
    """
    Run the feather display.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        random.seed(time.ticks_ms())

        width = tft.width()
        height = tft.height()
        half_height = (height >> 1) - 1

        tft.fill(s3lcd.BLACK)
        tft.show()

        wheel = 0
        counter = 1

        last_y = 0
        current_y = 0

        interval = 0
        increment = 0
        x_offsets = ()

        while True:
            if counter > interval:
                last_y, current_y, interval, increment, x_offsets = new_curve(
                    width,
                    half_height,
                    current_y,
                )
                counter = 0

            tween = int(between(last_y, current_y, counter * increment))

            draw_points(
                tft,
                x_offsets,
                width,
                half_height,
                tween,
                color_wheel(wheel),
            )

            tft.scroll(1, 0)

            delay_ms = tft.show(FRAME_TIME)
            time.sleep_ms(delay_ms)

            wheel = (wheel + 1) % COLOR_WHEEL_SIZE
            counter += 1

    finally:
        if tft is not None:
            tft.deinit()


main()