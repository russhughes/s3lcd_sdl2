"""
logo.py
=======

    Draw the MicroPython Logo.

"""

import random
import tft_config

# Change directory to the one containing this file so we can import
# modules and read files living next to this one.
tft_config.cd_to_path(__file__)

tft = tft_config.config(tft_config.WIDE)


def main():
    """
    Decode and draw jpg on display
    """

    try:
        tft.init()
        width=tft.width()
        height=tft.height()

        image = f'logo-{width}x{height}.jpg'
        print(f"Loading {image}")
        tft.jpg(image, 0, 0)
        tft.show()

    finally:
        tft.deinit()


main()
