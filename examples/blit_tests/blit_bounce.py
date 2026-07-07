"""
blit_bounce.py
==============

    Bounce a blitable buffer around the display to test visibility clipping.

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


def main():
    """
    Decode a JPG file and bounce the resulting buffer around the display.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)

        # Enable display.
        tft.init()

        width = tft.width()
        height = tft.height()

        bitmap, bitmap_width, bitmap_height = tft.jpg_decode("logo-64x64.jpg")

        col = width // 2 - bitmap_width // 2
        row = height // 2 - bitmap_height // 2

        xd = 1
        yd = 2

        while True:
            tft.clear(s3lcd.BLACK)
            tft.blit_buffer(bitmap, col, row, bitmap_width, bitmap_height)

            # Show and delay to get a consistent frame rate.
            time.sleep_ms(tft.show(FRAME_TIME))

            # Update the position to bounce the bitmap around the screen.
            col += xd
            if col <= -bitmap_width - 1 or col > width:
                xd = -xd

            row += yd
            if row <= -bitmap_height - 1 or row > height:
                yd = -yd

    finally:
        if tft is not None:
            tft.deinit()


main()