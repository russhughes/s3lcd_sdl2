"""
jpg_tests.py
============

    Randomly draw MicroPython logos on the display using various methods.

"""

import gc
import random
import time

import s3lcd
import tft_config


# Change directory to the one containing this file so we can import
# modules and read files living next to this one.
tft_config.cd_to_path(__file__)

gc.enable()
gc.collect()


def random_position(tft, bitmap_width, bitmap_height):
    """
    Return a random position where the bitmap fits fully on the display.
    """

    return (
        random.randint(0, tft.width() - bitmap_width),
        random.randint(0, tft.height() - bitmap_height),
    )


def main():
    """
    Decode and draw a JPG on the display using various methods.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)

        # Enable display.
        tft.init()

        # Read JPG file into a buffer without decoding.
        with open("logo-64x64.jpg", "rb") as file:
            jpg_logo = file.read()

        # Decode JPG file into a tuple containing (image, width, height).
        bitmap, bitmap_width, bitmap_height = tft.jpg_decode("logo-64x64.jpg")

        draw_count = 100

        while True:
            print(f"Drawing {draw_count} JPGs from a file", end=" ")
            tft.clear(s3lcd.BLACK)

            # Decode and draw JPGs from a file.
            start = time.ticks_ms()

            for _ in range(draw_count):
                x, y = random_position(tft, bitmap_width, bitmap_height)
                tft.jpg("logo-64x64.jpg", x, y, True)

            elapsed = time.ticks_diff(time.ticks_ms(), start)
            print(f"took {elapsed} ms.")

            tft.show()
            time.sleep(2)

            print(f"Drawing {draw_count} JPGs from a buffer", end=" ")
            tft.clear(s3lcd.BLACK)

            # Decode and draw JPGs from a buffer.
            start = time.ticks_ms()

            for _ in range(draw_count):
                x, y = random_position(tft, bitmap_width, bitmap_height)
                tft.jpg(jpg_logo, x, y, True)

            elapsed = time.ticks_diff(time.ticks_ms(), start)
            print(f"took {elapsed} ms.")

            tft.show()
            time.sleep(2)

            print(f"Drawing {draw_count} JPGs from a decoded buffer", end=" ")
            tft.clear(s3lcd.BLACK)

            # Draw decoded bitmap from the buffer created by jpg_decode().
            start = time.ticks_ms()

            for _ in range(draw_count):
                x, y = random_position(tft, bitmap_width, bitmap_height)
                tft.blit_buffer(bitmap, x, y, bitmap_width, bitmap_height)

            elapsed = time.ticks_diff(time.ticks_ms(), start)
            print(f"took {elapsed} ms.\n")

            tft.show()
            time.sleep(2)

    finally:
        if tft is not None:
            tft.deinit()


main()