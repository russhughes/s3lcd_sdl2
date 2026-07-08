"""
bitarray.py
===========

    An example using map_bitarray_to_rgb565 to draw sprites.

"""

import random
import time

import s3lcd
import tft_config

from micropython import const

SPRITE_WIDTH = const(16)
SPRITE_HEIGHT = const(16)

# Frames 0, 1, and 2 are Pac-Man animation frames.
# Frame 3 is blank and is used briefly when a sprite wraps.
SPRITE_FRAMES = const(3)
BLANK_FRAME = const(3)

FRAME_TIME = const(50)
MAX_PLACEMENT_TRIES = const(200)

SPRITE_BITMAPS = (
    bytearray(
        [
            0b00000000,
            0b00000000,
            0b00000001,
            0b11110000,
            0b00000111,
            0b11110000,
            0b00001111,
            0b11100000,
            0b00001111,
            0b11000000,
            0b00011111,
            0b10000000,
            0b00011111,
            0b00000000,
            0b00011110,
            0b00000000,
            0b00011111,
            0b00000000,
            0b00011111,
            0b10000000,
            0b00001111,
            0b11000000,
            0b00001111,
            0b11100000,
            0b00000111,
            0b11110000,
            0b00000001,
            0b11110000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
        ]
    ),
    bytearray(
        [
            0b00000000,
            0b00000000,
            0b00000011,
            0b11100000,
            0b00001111,
            0b11111000,
            0b00011111,
            0b11111100,
            0b00011111,
            0b11111100,
            0b00111111,
            0b11110000,
            0b00111111,
            0b10000000,
            0b00111100,
            0b00000000,
            0b00111111,
            0b10000000,
            0b00111111,
            0b11110000,
            0b00011111,
            0b11111100,
            0b00011111,
            0b11111100,
            0b00001111,
            0b11111000,
            0b00000011,
            0b11100000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
        ]
    ),
    bytearray(
        [
            0b00000000,
            0b00000000,
            0b00000111,
            0b11000000,
            0b00011111,
            0b11110000,
            0b00111111,
            0b11111000,
            0b00111111,
            0b11111000,
            0b01111111,
            0b11111100,
            0b01111111,
            0b11111100,
            0b01111111,
            0b11111100,
            0b01111111,
            0b11111100,
            0b01111111,
            0b11111100,
            0b00111111,
            0b11111000,
            0b00111111,
            0b11111000,
            0b00011111,
            0b11110000,
            0b00000111,
            0b11000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
        ]
    ),
    bytearray(
        [
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
            0b00000000,
        ]
    ),
)


def overlaps(sprite_a, sprite_b):
    """
    Return True if two sprite rectangles overlap.

    Touching edges are not considered overlap.
    """

    return (
        sprite_a.x < sprite_b.x + sprite_b.width
        and sprite_a.x + sprite_a.width > sprite_b.x
        and sprite_a.y < sprite_b.y + sprite_b.height
        and sprite_a.y + sprite_a.height > sprite_b.y
    )


class Pacman:
    """
    Track one Pac-Man sprite location and animation frame.
    """

    def __init__(self, sprites, display_width, display_height):
        self.width = SPRITE_WIDTH
        self.height = SPRITE_HEIGHT
        self.frame = random.randint(0, SPRITE_FRAMES - 1)

        max_x = display_width - self.width
        max_y = display_height - self.height

        for _ in range(MAX_PLACEMENT_TRIES):
            self.x = random.randint(0, max_x)
            self.y = random.randint(0, max_y)

            if not any(overlaps(self, sprite) for sprite in sprites):
                return

        # Fallback: allow placement even if the screen is crowded.
        self.x = random.randint(0, max_x)
        self.y = random.randint(0, max_y)

    def move(self, max_x):
        """
        Move the sprite one pixel to the right and update animation.
        """

        self.frame = (self.frame + 1) % SPRITE_FRAMES
        self.x += 1

        if self.x >= max_x:
            self.x = 0
            self.frame = BLANK_FRAME

    def draw(self, tft, frames):
        """
        Draw the sprite's current frame.
        """

        tft.blit_buffer(
            frames[self.frame],
            self.x,
            self.y,
            self.width,
            self.height,
        )


def create_frames(tft):
    """
    Convert 1-bit sprite bitmaps into RGB565 blitable buffers.
    """

    frames = []

    for bitmap in SPRITE_BITMAPS:
        frame = bytearray(SPRITE_WIDTH * SPRITE_HEIGHT * 2)

        tft.map_bitarray_to_rgb565(
            bitmap,
            frame,
            SPRITE_WIDTH,
            s3lcd.YELLOW,
            s3lcd.BLACK,
        )

        frames.append(frame)

    return frames


def create_sprites(display_width, display_height):
    """
    Create randomly placed Pac-Man sprites.
    """

    sprite_count = display_width // SPRITE_WIDTH
    sprite_count *= display_height // SPRITE_HEIGHT
    sprite_count //= 4

    sprites = []

    for _ in range(sprite_count):
        sprites.append(Pacman(sprites, display_width, display_height))

    return sprites


def main():
    """
    Draw sprites using map_bitarray_to_rgb565.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        random.seed(time.ticks_ms())
        display_width = tft.width()
        display_height = tft.height()
        max_x = display_width - SPRITE_WIDTH

        frames = create_frames(tft)
        sprites = create_sprites(display_width, display_height)

        while True:
            tft.fill(s3lcd.BLACK)

            for sprite in sprites:
                sprite.move(max_x)
                sprite.draw(tft, frames)

            time.sleep_ms(tft.show(FRAME_TIME))

    finally:
        if tft is not None:
            tft.deinit()


main()
