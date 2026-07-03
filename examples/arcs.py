"""
arcs.py
=======

  Arcs and Filled Arcs

Draw Arcs and Filled Arcs on the display.
"""

import time
import s3lcd
import tft_config

from micropython import const

# Constants
_FPS = const(30)              # Frames per second
_FRAME_TIME = (1000 // _FPS)  # Frame time in milliseconds
_STEP_SIZE = const(5)         # Step size for the color wheel
_SEGMENT_SIZE = const(5)      # Step size for the arcs
_MIN_FRACTION = const(20)     # Minimum fraction of the display's height
_MAX_FRACTION = const(100)    # Maximum fraction of the display's height
_FRACTION_STEP = const(33)    # Step size for the radii
_MAX_ANGLE = const(361)       # Maximum angle for the arcs


def color_wheel(step=1):
    """Generator that yields a 565 color from the color wheel"""
    position = 0
    while True:
        # Adjust the position within the range [0, 255)
        adjusted_position = (255 - position) % 255

        # Calculate the RGB values based on the adjusted position
        if adjusted_position < 85:
            r, g, b = 255 - adjusted_position * 3, 0, adjusted_position * 3
        elif adjusted_position < 170:
            adjusted_position -= 85
            r, g, b = 0, adjusted_position * 3, 255 - adjusted_position * 3
        else:
            adjusted_position -= 170
            r, g, b = adjusted_position * 3, 255 - adjusted_position * 3, 0

        # Yield the next color in the wheel
        yield s3lcd.color565(r, g, b)

        # Move to the next position in the wheel
        position = (position + step) % 255


def main():
    """
    This function initializes the display and draws a series of colored arcs in a continuous loop.
    """

    # Initialize the TFT display and fill it with black color
    tft = tft_config.config(tft_config.WIDE)
    tft.init()
    tft.fill(0)

    # Get the width and height of the display
    width, height = tft.width(), tft.height()

    # Calculate the center of the display
    center_x, center_y = width // 2, height // 2

    # The arcs radii are equal to the half of the display's smaller dimension
    radius_x = radius_y = min(center_x, center_y) -1

    # Create a color wheel generator
    wheel = color_wheel()

    # Get the current time in milliseconds
    last_frame_time = time.ticks_ms()

    # Enter an infinite loop
    while True:

        # The start angle for the arcs
        start_angle = 0

        # Draw a series of arcs with increasing start and end angles
        for end_angle in range(0, _MAX_ANGLE, _STEP_SIZE):
            # Draw a filled arc with a color from the color wheel
            tft.fill_arc(
                center_x,
                center_y,
                start_angle,
                end_angle,
                _SEGMENT_SIZE,
                radius_x,
                radius_y,
                next(wheel),
            )

            # Poll for any events and exit if the user closes the window
            while event := tft.poll_event():
                if event[0] == s3lcd.SDL_QUIT:
                    return

            # Draw a series of white arcs with with increasing radii
            for fraction in range(_MIN_FRACTION, _MAX_FRACTION, _FRACTION_STEP):
                # Calculate the radius based on the fraction of the display's height
                radius = int(fraction * center_y / 100 + 0.5)

                # Draw a white arc
                tft.arc(
                    center_x,
                    center_y,
                    start_angle,
                    end_angle,
                    _SEGMENT_SIZE,
                    radius,
                    radius,
                    1,
                    s3lcd.WHITE,
                )

                # tft.show() is called after drawing all the arcs to update the display
                # if passed a FRAME_TIME is will return the number of ms to sleep to
                # maintain the given framerate.

                delay_ms = tft.show(_FRAME_TIME)
                time.sleep_ms(delay_ms)

            # The start angle for the next arc is the end angle of the current arc
            start_angle = end_angle

# Call the main function
main()
