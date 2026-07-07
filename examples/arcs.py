"""
arcs.py
=======

    Arcs and filled arcs.

    Draw colored filled arcs and white outline arcs on the display.

"""

import time

import s3lcd
import tft_config

from micropython import const


_FPS = const(30)
_FRAME_TIME = const(1000 // _FPS)

_COLOR_STEP = const(1)
_ARC_STEP = const(5)
_SEGMENT_SIZE = const(5)

_MIN_FRACTION = const(20)
_MAX_FRACTION = const(100)
_FRACTION_STEP = const(33)

_MAX_ANGLE = const(361)


def color_wheel(step=_COLOR_STEP):
    """
    Yield RGB565 colors from a color wheel.
    """

    position = 0

    while True:
        pos = (255 - position) % 255

        if pos < 85:
            red = 255 - pos * 3
            green = 0
            blue = pos * 3

        elif pos < 170:
            pos -= 85
            red = 0
            green = pos * 3
            blue = 255 - pos * 3

        else:
            pos -= 170
            red = pos * 3
            green = 255 - pos * 3
            blue = 0

        yield s3lcd.color565(red, green, blue)

        position = (position + step) % 255


def poll_events(tft):
    """
    Return False if the SDL window was closed.
    """

    while True:
        event = tft.poll_event()

        if not event:
            return True

        if event[0] == s3lcd.SDL_QUIT:
            return False


def arc_radii(center_y):
    """
    Return the radii used for the white outline arcs.
    """

    return tuple(
        int(fraction * center_y / 100 + 0.5)
        for fraction in range(_MIN_FRACTION, _MAX_FRACTION, _FRACTION_STEP)
    )


def draw_outline_arcs(tft, center_x, center_y, start_angle, end_angle, radii):
    """
    Draw the white outline arcs for one arc segment.
    """

    for radius in radii:
        tft.arc(
            center_x,
            center_y,
            start_angle,
            end_angle,
            _SEGMENT_SIZE,
            radius,
            radius,
            1,
            s3lcd.WHITE,
        )


def main():
    """
    Draw animated arcs continuously.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()
        tft.fill(s3lcd.BLACK)

        width = tft.width()
        height = tft.height()

        center_x = width // 2
        center_y = height // 2

        radius = min(center_x, center_y) - 1
        radii = arc_radii(center_y)

        wheel = color_wheel()

        while True:
            start_angle = 0

            for end_angle in range(0, _MAX_ANGLE, _ARC_STEP):
                tft.fill_arc(
                    center_x,
                    center_y,
                    start_angle,
                    end_angle,
                    _SEGMENT_SIZE,
                    radius,
                    radius,
                    next(wheel),
                )

                draw_outline_arcs(
                    tft,
                    center_x,
                    center_y,
                    start_angle,
                    end_angle,
                    radii,
                )

                if not poll_events(tft):
                    return

                delay_ms = tft.show(_FRAME_TIME)
                time.sleep_ms(delay_ms)

                start_angle = end_angle

    finally:
        if tft is not None:
            tft.deinit()


main()
