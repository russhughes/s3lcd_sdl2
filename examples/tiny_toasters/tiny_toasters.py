"""
tiny_toasters.py
================

    Flying Tiny Toasters for smaller displays, such as the ST7735.

    Uses spritesheet from CircuitPython_Flying_Toasters pendant project:
    https://learn.adafruit.com/circuitpython-sprite-animation-pendant-mario-clouds-flying-toasters

    Convert spritesheet BMP to a tft.bitmap() compatible Python module using:

        python3 ./sprites2bitmap.py ttoasters.bmp 32 32 4 > ttoast_bitmaps.py

"""

import gc
import random
import time

import s3lcd
import tft_config

import ttoast_bitmaps as toast_bitmaps

# Change directory to the one containing this file so we can import
# modules and read files living next to this one.
tft_config.cd_to_path(__file__)


TOASTER_FRAMES = (0, 1, 2, 3)
TOAST_FRAMES = (4,)

SPRITE_FRAMES = (
    TOAST_FRAMES,
    TOASTER_FRAMES,
    TOAST_FRAMES,
    TOASTER_FRAMES,
    TOASTER_FRAMES,
)

FRAME_DELAY = 0.05
AVOID_FRAMES = 32
START_RETRIES = 10


def overlaps(a_col, a_row, a_width, a_height, b_col, b_row, b_width, b_height):
    """
    Return True if two rectangles overlap.
    """

    return (
        a_col < b_col + b_width
        and a_col + a_width > b_col
        and a_row < b_row + b_height
        and a_row + a_height > b_row
    )


def random_start(tft, bitmaps):
    """
    Return a random start position near the top or right edge.
    """

    max_col = tft.width() - bitmaps.WIDTH
    max_row = tft.height() - bitmaps.HEIGHT

    if max_col <= 0 or max_row <= 0:
        return 0, 0

    if random.getrandbits(1):
        # Start along the top edge.
        col = random.randint(bitmaps.WIDTH // 2, max_col)
        row = -random.randint(0, bitmaps.HEIGHT // 2)
    else:
        # Start along the right edge, biased toward the upper half.
        col = tft.width() + random.randint(0, bitmaps.WIDTH // 2)
        row = random.randint(0, max_row // 2)

    return col, row


class Sprite:
    """
    Animated toaster or toast sprite.
    """

    def __init__(self, tft, bitmaps, frames):
        self.tft = tft
        self.bitmaps = bitmaps
        self.frames = frames

        self.width = bitmaps.WIDTH
        self.height = bitmaps.HEIGHT

        self.frame = random.randrange(len(frames))

        self.col = 0
        self.row = 0

        self.dx = -2
        self.dy = 2

        self.normal_dx = self.dx
        self.normal_dy = self.dy

        self.avoid_frames = 0

    def set_random_speed(self):
        """
        Set a normal down-left Flying Toasters movement speed.
        """

        self.dx = -random.randint(2, 5)
        self.dy = random.randint(1, 3)

        self.normal_dx = self.dx
        self.normal_dy = self.dy

    def is_on_screen(self):
        """
        Return True if any part of the sprite is visible on the display.
        """

        return (
            self.col < self.tft.width()
            and self.col + self.width > 0
            and self.row < self.tft.height()
            and self.row + self.height > 0
        )

    def is_finished(self):
        """
        Return True once the sprite has completely left the left or bottom edge.
        """

        return self.col + self.width <= 0 or self.row >= self.tft.height()

    def would_overlap(self, other, next_col, next_row):
        """
        Return True if the proposed position overlaps another visible sprite.
        """

        return overlaps(
            next_col,
            next_row,
            self.width,
            self.height,
            other.col,
            other.row,
            other.width,
            other.height,
        )

    def hits_any_sprite(self, sprites, next_col, next_row):
        """
        Return True if the proposed position overlaps another visible sprite.
        """

        for other in sprites:
            if other is self:
                continue

            if not other.is_on_screen():
                continue

            if self.would_overlap(other, next_col, next_row):
                return True

        return False

    def reset(self, sprites):
        """
        Move the sprite back to the top/right side with a new flight speed.
        """

        self.set_random_speed()
        self.avoid_frames = 0

        for _ in range(START_RETRIES):
            col, row = random_start(self.tft, self.bitmaps)

            if not self.hits_any_sprite_at(sprites, col, row):
                self.col = col
                self.row = row
                return

        # If no clean start was found, place it just outside the top-right.
        self.col = self.tft.width()
        self.row = -self.height

    def hits_any_sprite_at(self, sprites, col, row):
        """
        Return True if the given position overlaps another visible sprite.
        """

        for other in sprites:
            if other is self:
                continue

            if not other.is_on_screen():
                continue

            if overlaps(
                col,
                row,
                self.width,
                self.height,
                other.col,
                other.row,
                other.width,
                other.height,
            ):
                return True

        return False

    def start_avoidance(self):
        """
        Temporarily steer around another sprite.
        """

        if self.avoid_frames == 0:
            self.normal_dx = self.dx
            self.normal_dy = self.dy

        self.dx = -1
        self.dy = 3
        self.avoid_frames = AVOID_FRAMES

    def update_avoidance(self):
        """
        Restore normal flight after the avoidance period ends.
        """

        if self.avoid_frames:
            self.avoid_frames -= 1

            if self.avoid_frames == 0:
                self.dx = self.normal_dx
                self.dy = self.normal_dy

    def move(self, sprites):
        """
        Advance the animation frame and move the sprite.
        """

        self.frame = (self.frame + 1) % len(self.frames)

        next_col = self.col + self.dx
        next_row = self.row + self.dy

        if self.hits_any_sprite(sprites, next_col, next_row):
            self.start_avoidance()

            avoid_col = self.col + self.dx
            avoid_row = self.row + self.dy

            if not self.hits_any_sprite(sprites, avoid_col, avoid_row):
                next_col = avoid_col
                next_row = avoid_row
            else:
                # Do not step into an overlap.
                next_col = self.col
                next_row = self.row

        self.col = next_col
        self.row = next_row

        self.update_avoidance()

        if self.is_finished():
            self.reset(sprites)

    def draw(self):
        """
        Draw the current animation frame.
        """

        if self.is_on_screen():
            self.tft.bitmap(
                self.bitmaps,
                self.col,
                self.row,
                self.frames[self.frame],
            )


def create_sprites(tft):
    """
    Create the toaster and toast sprites.
    """

    sprites = []

    for frames in SPRITE_FRAMES:
        sprite = Sprite(tft, toast_bitmaps, frames)
        sprite.reset(sprites)
        sprites.append(sprite)

    return sprites


def main():
    """
    Animate tiny flying toaster sprites.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        sprites = create_sprites(tft)

        while True:
            tft.fill(s3lcd.BLACK)

            for sprite in sprites:
                sprite.move(sprites)
                sprite.draw()

            tft.show()
            gc.collect()
            time.sleep(FRAME_DELAY)

    finally:
        if tft is not None:
            tft.deinit()


main()
