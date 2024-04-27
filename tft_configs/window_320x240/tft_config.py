""" SDL2 display """

import s3lcd


TFA = 0
BFA = 0
WIDE = 1
TALL = 0


def config(rotation=0, width=320, height=240, options=0):
    """Configure the display and return an ESPLCD instance."""
    return s3lcd.Display(
        width, height, x_scale=1, y_scale=1, options=options
    )

def deinit(tft, display_off=False):
    """Take an ESPLCD instance and Deinitialize the display."""
    pass
