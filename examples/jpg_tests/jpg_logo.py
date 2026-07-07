"""
logo.py
=======

    Draw the MicroPython Logo.

"""
import time

import tft_config

# Change directory to the one containing this file so we can import
# modules and read files living next to this one.
tft_config.cd_to_path(__file__)


def main():
    """
    Decode and draw jpg on display
    """

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()
        width = tft.width()
        height = tft.height()

        image = f"logo-{width}x{height}.jpg"
        print(f"Loading {image}")
        tft.jpg(image, 0, 0)
        tft.show()
        time.sleep(5)

    finally:
        tft.deinit()


main()
