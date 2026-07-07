"""
png_bounce.py
=============

    Bounce a PNG around the display to test visibility clipping.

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

LOGO_WIDTH = 30
LOGO_HEIGHT = 30
FRAME_RATE = 45
FRAME_TIME = 1000 // FRAME_RATE


def main():
    """
    Bounce a PNG around the display.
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

        # Read PNG file into buffer without decoding.
        with open("alien.png", "rb") as file:
            alien = file.read()

        while True:
            last = time.ticks_ms()

            tft.png(alien, col, row)
            tft.show()
            tft.clear(s3lcd.BLACK)

            # Update the position to bounce the bitmap around the screen.
            col += xd
            if col <= -LOGO_WIDTH - 1 or col > width:
                xd = -xd

            row += yd
            if row <= -LOGO_HEIGHT - 1 or row > height:
                yd = -yd

            elapsed = time.ticks_diff(time.ticks_ms(), last)

            if elapsed < FRAME_TIME:
                time.sleep_ms(FRAME_TIME - elapsed)

    finally:
        if tft is not None:
            tft.deinit()


main()
