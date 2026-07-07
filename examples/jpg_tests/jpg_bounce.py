"""
bounce_jpg.py
=============

    Bounce a JPG around the display to test visibility clipping.

"""

import gc
import time

import s3lcd
import tft_config


# Change directory to the one containing this file so we can import
# modules and read files living next to this one.
tft_config.cd_to_path(__file__)

gc.enable()
gc.collect()

FRAME_TIME = 20  # ms
LOGO_WIDTH = 64
LOGO_HEIGHT = 64


def main():
    """
    Bounce a JPG around the display.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)

        # Enable display.
        tft.init()

        width = tft.width()
        height = tft.height()

        col = width // 2 - LOGO_WIDTH // 2
        row = height // 2 - LOGO_HEIGHT // 2

        xd = 3
        yd = 2

        filename = f'logo-{LOGO_WIDTH}x{LOGO_HEIGHT}.jpg'

        with open(filename, "rb") as file:
            jpg_logo = file.read()

        while True:
            tft.jpg(jpg_logo, col, row)
            time.sleep_ms(tft.show(FRAME_TIME))
            tft.clear(s3lcd.BLACK)

            # Update the position to bounce the bitmap around the screen.
            col += xd
            if col <= -LOGO_WIDTH - 1 or col > width:
                xd = -xd

            row += yd
            if row <= -LOGO_HEIGHT - 1 or row > height:
                yd = -yd

    finally:
        if tft is not None:
            tft.deinit()


main()
