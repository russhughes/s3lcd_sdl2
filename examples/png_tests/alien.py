"""
alien.py
========

    Randomly draw alien.png to test alpha-channel masking.

    The alien.png is from the Erik Flowers Weather Icons available from
    https://github.com/erikflowers/weather-icons and is licensed under
    SIL OFL 1.1.

"""

import gc
import random

import tft_config


# Change directory to the one containing this file so we can import
# modules and read files living next to this one.
tft_config.cd_to_path(__file__)

gc.enable()
gc.collect()

ALIEN_WIDTH = 32
ALIEN_HEIGHT = 32


def main():
    """
    Decode and draw a PNG on the display.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        width = tft.width()
        height = tft.height()

        # Display the PNG in random locations.
        while True:
            x = random.randint(0, width - ALIEN_WIDTH)
            y = random.randint(0, height - ALIEN_HEIGHT)

            tft.png("alien.png", x, y)
            tft.show()

    finally:
        if tft is not None:
            tft.deinit()


main()
