"""
proverbs.py
===========

    Display what I hope are proverbs in simplified Chinese to test
    UTF-8 font support.

"""

import time

import notosanssc as font
import s3lcd
import tft_config


# Change directory to the one containing this file so we can import
# modules and read files living next to this one.
tft_config.cd_to_path(__file__)


PROVERBS = (
    "一口吃不成胖子",
    "万事起头难",
    "熟能生巧",
    "冰冻三尺，非一日之寒",
    "三个臭皮匠，胜过诸葛亮",
    "今日事，今日毕",
    "师父领进门，修行在个人",
    "欲速则不达",
    "百闻不如一见",
    "不入虎穴，焉得虎子",
)

COLORS = (
    s3lcd.RED,
    s3lcd.GREEN,
    s3lcd.BLUE,
    s3lcd.CYAN,
    s3lcd.MAGENTA,
    s3lcd.YELLOW,
    s3lcd.WHITE,
)


def cycle(items):
    """
    Yield items from a sequence repeatedly.
    """

    while True:
        for item in items:
            yield item


def draw_centered_lines(tft, lines, color):
    """
    Draw multiple lines centered on the display.
    """

    line_height = font.HEIGHT + 8
    half_height = tft.height() // 2
    half_width = tft.width() // 2
    half_lines_height = len(lines) * line_height // 2

    for index, line in enumerate(lines):
        half_line_width = tft.write_len(font, line) // 2

        tft.write(
            font,
            line,
            half_width - half_line_width,
            half_height - half_lines_height + index * line_height,
            color,
        )


def main():
    """
    Display simplified Chinese proverbs using a UTF-8 font.
    """

    tft = None
    colors = cycle(COLORS)

    try:
        tft = tft_config.config(tft_config.WIDE)

        # Initialize display.
        tft.init()
        tft.fill(s3lcd.BLACK)

        while True:
            for proverb in PROVERBS:
                proverb_lines = proverb.split("，")
                color = next(colors)

                tft.fill(s3lcd.BLACK)
                draw_centered_lines(tft, proverb_lines, color)
                tft.show()

                time.sleep(5)

    finally:
        if tft is not None:
            tft.deinit()


main()
