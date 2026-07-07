"""
draw.py
=======

    Decode and draw text using lines from a Hershey font module.

"""

import time
import s3lcd
import tft_config

import scripts

# hershey font data is encoded as signed bytes with an offset of 0x52 (82)
OFFSET_BASE = 0x52


tft = tft_config.config(tft_config.WIDE)


def _u8(buf, off):
    """Unsigned byte at offset (0..255)."""

    return buf[off] & 0xFF

def _u16(buf, off):
    """Unsigned 16-bit little-endian value at offset."""
    return _u8(buf, off) | (_u8(buf, off + 1) << 8)

def _s8(buf, off):
    """Signed byte at offset (-128..127)."""
    v = buf[off] & 0xFF
    return v - 256 if v > 127 else v


def draw_hershey(font, text, x, y, color=s3lcd.RED, scale=1.0):
    """
    Draw ``text`` using a Hershey font table.

    Parameters
    - ``font``: font module
    - ``text``: string to draw
    - ``x, y``: start position
    - ``color``: color to draw
    - ``scale``: font scale factor
    """

    # The index tells us where in the font data to find each character's definition.
    # the font_data is a sequence of bytes encoding the number of vertices, left
    # and right extents, and vertex coordinates.
    index = font.INDEX
    font_data = font.FONT

    pos_x = int(x)
    pos_y = int(y)

    for ch in str(text):
        code = ord(ch)
        # Check that the character code is within the supported range of the font.
        # If not, skip it.
        if (not font.FIRST <= code <= font.LAST):
            continue

        # Calculate the offset in the font data for this character using the index.
        # Each character's entry in the index is 2 bytes, so we multiply the
        # character code (after subtracting the font's FIRST code) by 2 to get the
        # correct position in the index.
        idx = (code - font.FIRST) * 2

        # Read the offset for this character from the index. The offset is a 16-bit
        # little-endian value, so we combine two bytes to get the full offset.
        offset = _u16(index, idx)

        # Read the number of vertices, left and right extents from the font data
        length = _u8(font_data, offset)
        left = int(scale * (_s8(font_data, offset+1) - OFFSET_BASE) + 0.5)
        right = int(scale * (_s8(font_data, offset+2) - OFFSET_BASE) + 0.5)
        offset += 3

        # The width of the character is the difference between the
        # right and left extents.
        width = right - left

        if length:
            start_x = start_y = None
            pen_up = True

            # Each vertex is encoded as a pair of signed bytes (x, y) with an offset.
            # A value of 32 (space) indicates a pen-up move.
            for _ in range(length):
                if _u8(font_data, offset) == 32:  # pen-up marker
                    offset += 2
                    pen_up = True
                    continue

                # Read the vertex coordinates and apply the Hershey coordinate offset.
                vx = int(scale * (_s8(font_data, offset) - OFFSET_BASE) + 0.5)
                vy = int(scale * (_s8(font_data, offset + 1) - OFFSET_BASE) + 0.5)
                offset += 2

                # Calculate the actual position on the screen.
                to_x = pos_x + vx - left
                to_y = pos_y + vy

                # Draw only when we already have a previous point and the pen is down.
                if start_x is not None and not pen_up:
                    tft.line(start_x, start_y, to_x, to_y, color)

                    # Call tft.show() to update the display
                    tft.show()

                    # Small delay to visualize the drawing process step by step.
                    time.sleep(0.1)

                # The current point becomes the previous point for the next segment.
                start_x, start_y = to_x, to_y
                pen_up = False

        # After drawing the character, we move the x position by the width of the
        # character to prepare for the next character. This ensures that characters
        # are spaced correctly.
        pos_x += width


def main():
    """Main function to initialize the display and draw "Hello" using the Hershey font."""
    tft.init()
    tft.fill(s3lcd.BLACK)
    draw_hershey(scripts, "Hello", 60, 100, s3lcd.RED, 3.0)

    time.sleep(5)


if __name__ == "__main__":
    main()