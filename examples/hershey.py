"""
hershey.py
==========

    Demo program that draws greetings on display cycling through Hershey
    fonts and colors.

"""

import time

import s3lcd
import tft_config

# Load several frozen fonts from flash.
import greeks
import italicc
import italiccs
import meteo
import romanc
import romancs
import romand
import romanp
import romans
import scriptc
import scripts

from micropython import const

FRAME_TIME = const(1000 // 45)

COLORS = (
    s3lcd.RED,
    s3lcd.GREEN,
    s3lcd.BLUE,
    s3lcd.CYAN,
    s3lcd.MAGENTA,
    s3lcd.YELLOW,
    s3lcd.WHITE,
)

FONTS = (
    greeks,
    italicc,
    italiccs,
    meteo,
    romanc,
    romancs,
    romand,
    romanp,
    romans,
    scriptc,
    scripts,
)

GREETINGS = (
    "Ahoy!",
    "Bonjour!",
    "Bonsoir!",
    "Buenos Dias!",
    "Buenas tardes!",
    "Buenas Noches!",
    "Ciao!",
    "Dude!",
    "Good Morning!",
    "Good Day!",
    "Good Evening!",
    "Hello!",
    "Hey!",
    "Hi!",
    "Hiya!",
    "Hola!",
    "How Are You?",
    "How Goes It?",
    "Howdy!",
    "How you doing?",
    "Konnichiwa!",
    "Salut!",
    "Shalom!",
    "Welcome!",
    "What's Up?",
)


def next_index(index, count):
    """
    Return the next index, wrapping at count.
    """

    index += 1

    if index >= count:
        return 0

    return index


def display_scale(width):
    """
    Return a Hershey font scale for the display width.
    """

    if width > 240:
        return 1.5

    if width > 80:
        return 1

    return 0.5


def create_font_info():
    """
    Create font metadata.

    Each entry contains:

        current font,
        next font height

    The next font height is used to calculate how far to scroll before
    drawing the next greeting.
    """

    font_info = []
    font_count = len(FONTS)

    for index, font in enumerate(FONTS):
        next_font = FONTS[(index + 1) % font_count]
        font_info.append((font, next_font.HEIGHT))

    return tuple(font_info)


def create_greeting_info():
    """
    Create greeting metadata.

    Each entry contains:

        list of words in the current greeting,
        number of lines in the next greeting

    The next greeting line count is used to calculate the scroll distance,
    matching the behavior of the original version.
    """

    greeting_info = []
    greeting_count = len(GREETINGS)

    for index, greeting in enumerate(GREETINGS):
        next_greeting = GREETINGS[(index + 1) % greeting_count]
        next_line_count = next_greeting.count(" ") + 1

        greeting_info.append(
            (
                greeting.split(),
                next_line_count,
            )
        )

    return tuple(greeting_info)


def draw_greeting(tft, font, words, width, height, color, scale):
    """
    Draw one greeting at the bottom of the display.

    Words are drawn in reverse order so scrolling reveals the greeting
    in the same order as the original.
    """

    for index, word in enumerate(reversed(words)):
        word_width = tft.draw_len(font, word, scale)

        if word_width > width:
            x = 0
        else:
            x = width // 2 - word_width // 2

        y = height - ((index + 1) * font.HEIGHT) % height

        tft.draw(font, word, x, y, color, scale)


def wait_for_frame(start_ticks):
    """
    Sleep long enough to maintain the target frame time.
    """

    elapsed = time.ticks_diff(time.ticks_ms(), start_ticks)

    if elapsed < FRAME_TIME:
        time.sleep_ms(FRAME_TIME - elapsed)


def main():
    """
    Scroll greetings while cycling through Hershey fonts and colors.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.TALL, options=s3lcd.WRAP_V)
        tft.init()
        tft.fill(s3lcd.BLACK)

        width = tft.width()
        height = tft.height()
        scale = display_scale(width)

        font_info = create_font_info()
        greeting_info = create_greeting_info()

        font_index = 0
        greeting_index = 0
        color_index = 0

        to_scroll = 0

        while True:
            start_ticks = time.ticks_ms()

            if to_scroll == 0:
                font, next_font_height = font_info[font_index]
                words, next_line_count = greeting_info[greeting_index]
                color = COLORS[color_index]

                to_scroll = int(next_line_count * next_font_height + 4 * scale)

                draw_greeting(
                    tft,
                    font,
                    words,
                    width,
                    height,
                    color,
                    scale,
                )

                font_index = next_index(font_index, len(font_info))
                greeting_index = next_index(greeting_index, len(greeting_info))
                color_index = next_index(color_index, len(COLORS))

            tft.show()
            tft.scroll(0, -1)

            to_scroll -= 1

            wait_for_frame(start_ticks)

    finally:
        if tft is not None:
            tft.deinit()


main()
