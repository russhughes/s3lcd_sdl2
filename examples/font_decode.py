"""
font_decode.py
==============

    Example showing how to decode glyph bitmaps from a font module.

"""

from proverbs import notosanssc as font


TEXT = "师父领进门，修行在个人"

PIXEL_ON = "#"
PIXEL_OFF = " "


def find_glyph_index(glyph):
    """
    Return the index of glyph in font.MAP.

    This is written as a simple loop for clarity.
    """

    for index in range(len(font.MAP)):
        if font.MAP[index] == glyph:
            return index

    return -1


def get_bitmap_offset(glyph_index):
    """
    Return the starting bit offset for one glyph bitmap.

    The offset is stored in font.OFFSETS using font.OFFSET_WIDTH bytes.
    The bytes are stored most-significant byte first.
    """

    first_byte = glyph_index * font.OFFSET_WIDTH
    offset = 0

    for byte_number in range(font.OFFSET_WIDTH):
        offset = offset * 256
        offset = offset + font.OFFSETS[first_byte + byte_number]

    return offset


def get_bitmap_bit(bit_number):
    """
    Return one bit from font.BITMAPS.

    bit_number is a bit offset, not a byte offset.
    """

    byte_index = bit_number // 8
    bit_index = bit_number % 8

    byte_value = font.BITMAPS[byte_index]

    # Bits are read from left to right, so bit 0 is the high bit.
    mask = 1 << (7 - bit_index)

    if byte_value & mask:
        return 1

    return 0


def get_pixel_color(bit_number):
    """
    Return the color value for one pixel.

    Each pixel uses font.BPP bits. For a 1-bit-per-pixel font, this returns
    either 0 or 1. For a multi-bit font, it returns a larger color index.
    """

    color = 0

    for _ in range(font.BPP):
        bit_value = get_bitmap_bit(bit_number)

        color = color * 2
        color = color + bit_value

        bit_number = bit_number + 1

    return color


def print_glyph(glyph):
    """
    Decode and print one glyph.
    """

    print(glyph)

    glyph_index = find_glyph_index(glyph)

    if glyph_index < 0:
        print("Missing glyph")
        print()
        return

    glyph_width = font.WIDTHS[glyph_index]
    bit_number = get_bitmap_offset(glyph_index)

    for row in range(font.HEIGHT):
        for column in range(glyph_width):
            color = get_pixel_color(bit_number)

            if color:
                print(PIXEL_ON, end="")
            else:
                print(PIXEL_OFF, end="")

            bit_number = bit_number + font.BPP

        print()

    print()


def main():
    """
    Decode and print each glyph in TEXT.
    """

    for glyph in TEXT:
        print_glyph(glyph)


main()
