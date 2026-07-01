"""
This module provides a simple configuration function for creating a display
object with the correct settings for running the examples.

It also includes a helper that changes the working directory to the program’s
directory when passed __FILE__. This makes it easier to load fonts and other
resources stored next to the example scripts.
"""

import os
import sys
import s3lcd

TFA = 0
BFA = 0
WIDE = 1
TALL = 0


def cd_to_path(path):
    """
    Change directory to the given path.

    This is useful for examples that need to load resources like fonts or
    bitmaps that are stored next to the example script.
    """

    # If `path` is absolute, use it directly; otherwise join with cwd.
    if path.startswith("/"):
        file_path = path
    else:
        file_path = os.getcwd() + "/" + path

    # Extract the directory portion.
    if "/" in file_path:
        dir_path = file_path.rsplit("/", 1)[0]
    else:
        dir_path = file_path

    os.chdir(dir_path)


def config(rotation=0, width=320, height=240, options=0):
    """Return a ready-to-use ``s3lcd.Display`` for running examples.

    The display is scaled on the host (`x_scale=3`, `y_scale=2`) so
    examples look closer to the real device. ``rotation`` is kept
    for API compatibility but isn't used on the host.
    """
    if rotation == WIDE:
        width, height = 320, 240
        x_scale, y_scale = 2, 2

    elif rotation == TALL:
        width, height = 240, 320
        x_scale, y_scale = 2, 2

    return s3lcd.Display(width, height, x_scale=x_scale, y_scale=y_scale, options=options)


def deinit(tft, display_off=False):
    """Tear down the display.

    On the host this is a no-op kept for compatibility with the
    microcontroller API. ``display_off`` is accepted for parity.
    """
    pass
