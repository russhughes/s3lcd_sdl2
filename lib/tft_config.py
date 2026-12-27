"""
This module provides a simple configuration function for creating a display
object with the correct settings for running the examples.

It also includes a helper that changes the working directory to the program’s
directory when passed __FILE__. This makes it easier to load fonts and other
resources stored next to the example scripts.
"""

import os
import s3lcd

TFA = 0
BFA = 0
WIDE = 1
TALL = 0


def cd_to_path(path):
    """Switch to the directory containing the running example.

    Args:
        path: Script filename, usually __file__, with Unix or Windows separators.
    """
    path = path.replace("\\", "/")
    if "/" in path:
        os.chdir(path[:path.rfind("/") + 1])


def config(rotation=0, width=320, height=240, options=0):
    """Return a ready-to-use ``s3lcd.Display`` for running examples.

    The display is scaled on the host (`x_scale=3`, `y_scale=2`) so
    examples look closer to the real device. ``rotation`` is kept
    for API compatibility but isn't used on the host.
    """
    if rotation == WIDE:
        width, height = 320, 240
        x_scale, y_scale = 1, 1

    elif rotation == TALL:
        width, height = 240, 320
        x_scale, y_scale = 1, 1

    return s3lcd.Display(width, height, x_scale=x_scale, y_scale=y_scale, options=options)


def deinit(tft, display_off=False):
    """Tear down the display.

    On the host this is a no-op kept for compatibility with the
    microcontroller API. ``display_off`` is accepted for parity.
    """
    pass
