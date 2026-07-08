"""
paint.py
========

    A very simple paint program to demonstrate using SDL2 mouse events.

"""

from micropython import const

import s3lcd
import tft_config

COLORS = (
    s3lcd.BLACK,
    s3lcd.BLUE,
    s3lcd.RED,
    s3lcd.GREEN,
    s3lcd.CYAN,
    s3lcd.MAGENTA,
    s3lcd.YELLOW,
    s3lcd.WHITE,
)

MIN_SWATCH_SIZE = const(16)


def compute_swatches(display_width, display_height, colors):
    """
    Return swatch geometry based on display size.

    Returns:
        count, swatch_width, swatch_height, swatch_y
    """

    count = len(colors)
    swatch_height = max(MIN_SWATCH_SIZE, display_height // 8)
    swatch_width = max(MIN_SWATCH_SIZE, display_width // count)
    swatch_y = display_height - swatch_height

    return count, swatch_width, swatch_height, swatch_y


def draw_swatches(tft, colors, swatch_width, swatch_height, swatch_y):
    """
    Draw the color swatches along the bottom of the display.
    """

    for index, color in enumerate(colors):
        x = index * swatch_width
        tft.fill_rect(x, swatch_y, swatch_width, swatch_height, color)


def draw_swatch(tft, index, color, swatch_width, swatch_height, swatch_y):
    """
    Draw one normal, unhighlighted swatch.
    """

    x = index * swatch_width
    tft.fill_rect(x, swatch_y, swatch_width, swatch_height, color)


def draw_selected_swatch(tft, index, color, swatch_width, swatch_height, swatch_y):
    """
    Highlight one swatch by drawing a white border around its color.
    """

    x = index * swatch_width
    border = max(2, min(swatch_width, swatch_height) // 8)

    if border * 2 >= swatch_width or border * 2 >= swatch_height:
        border = 1

    tft.fill_rect(x, swatch_y, swatch_width, swatch_height, s3lcd.WHITE)
    tft.fill_rect(
        x + border,
        swatch_y + border,
        swatch_width - border * 2,
        swatch_height - border * 2,
        color,
    )


def select_color(
    tft,
    x,
    current_index,
    colors,
    swatch_count,
    swatch_width,
    swatch_height,
    swatch_y,
):
    """
    Select a color based on the x coordinate of a swatch click.

    Returns:
        new_index, new_color
    """

    new_index = x // swatch_width

    if new_index >= swatch_count:
        new_index = swatch_count - 1

    if new_index == current_index:
        return current_index, colors[current_index]

    draw_swatch(
        tft,
        current_index,
        colors[current_index],
        swatch_width,
        swatch_height,
        swatch_y,
    )

    draw_selected_swatch(
        tft,
        new_index,
        colors[new_index],
        swatch_width,
        swatch_height,
        swatch_y,
    )

    return new_index, colors[new_index]


def draw_interface(tft, width, height):
    """
    Clear the display and draw the swatch bar.

    Returns:
        swatch_count, swatch_width, swatch_height, swatch_y
    """

    tft.fill(s3lcd.BLACK)

    swatch_count, swatch_width, swatch_height, swatch_y = compute_swatches(
        width,
        height,
        COLORS,
    )

    draw_swatches(tft, COLORS, swatch_width, swatch_height, swatch_y)

    return swatch_count, swatch_width, swatch_height, swatch_y


def main():
    """
    Interactive paint program.

    Click a swatch to change color. Drag above the swatches to draw.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        width = tft.width()
        height = tft.height()

        swatch_count, swatch_width, swatch_height, swatch_y = draw_interface(
            tft,
            width,
            height,
        )

        current_index = 0
        current_color = COLORS[current_index]

        draw_selected_swatch(
            tft,
            current_index,
            current_color,
            swatch_width,
            swatch_height,
            swatch_y,
        )

        tft.show()

        drawing = False
        previous_x = 0
        previous_y = 0

        while True:
            changed = False

            while True:
                event = tft.poll_event()

                if not event:
                    break

                event_type = event[s3lcd.TYPE]

                if event_type == s3lcd.SDL_QUIT:
                    return

                if event_type == s3lcd.SDL_MOUSEBUTTONDOWN:
                    x = event[s3lcd.X]
                    y = event[s3lcd.Y]

                    if y >= swatch_y:
                        current_index, current_color = select_color(
                            tft,
                            x,
                            current_index,
                            COLORS,
                            swatch_count,
                            swatch_width,
                            swatch_height,
                            swatch_y,
                        )
                        changed = True
                    else:
                        drawing = True
                        previous_x = x
                        previous_y = y

                elif event_type == s3lcd.SDL_MOUSEBUTTONUP:
                    drawing = False

                elif event_type == s3lcd.SDL_MOUSEMOTION and drawing:
                    x = event[s3lcd.X]
                    y = event[s3lcd.Y]

                    # Do not draw into the swatch bar.
                    if y < swatch_y:
                        tft.line(previous_x, previous_y, x, y, current_color)
                        previous_x = x
                        previous_y = y
                        changed = True

            if changed:
                tft.show()

    finally:
        if tft is not None:
            tft.deinit()


main()
