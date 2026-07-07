"""
in_the_ceiling.py
=================

    Lets not spoil the fun.

"""

import math
import random
import time

import s3lcd
import tft_config
import vga2_bold_16x32 as font

from micropython import const


# Change directory to the one containing this file so we can import
# modules and read files living next to this one.
tft_config.cd_to_path(__file__)


_FPS = const(30)
_FRAME_TIME = const(1000 // _FPS)

_RING_COUNT = const(4)
_TICK_COUNT = const(24)
_BLIP_COUNT = const(3)

_SWEEP_STEP = const(3)
_SWEEP_TRAILS = const(5)
_SWEEP_TRAIL_STEP = const(4)

_BLIP_RADIUS = const(3)
_BLIP_HIT_WIDTH = const(5)
_BLIP_FADE_FRAMES = const(100)
_BLIP_MIN_ALPHA = const(25)
_BLIP_MAX_ALPHA = const(255)

_BLIP_EDGE_MARGIN = const(8)
_BLIP_MIN_RADIUS = const(8)
_BLIP_MOVE_EVERY = const(10)

_GAME_OVER_DELAY = const(50)
_GAME_OVER_WAIT = const(5000)

_CRACK_IMAGE = "cracked_screen_320x240.png"

_BACKGROUND = s3lcd.BLACK
_GRID = s3lcd.color565(0, 80, 0)
_GRID_BRIGHT = s3lcd.color565(0, 180, 0)
_SWEEP_DIM = s3lcd.color565(0, 100, 0)
_BLIP_COLOR = s3lcd.color565(90, 255, 70)


def point_on_circle(center_x, center_y, radius, angle):
    """
    Return an x, y point on a circle for a clockwise screen angle.

    0 degrees points upward. Angles increase clockwise.
    """

    radians = math.radians(angle - 90)

    return (
        center_x + int(math.cos(radians) * radius),
        center_y + int(math.sin(radians) * radius),
    )


def sweep_crossed_angle(previous_angle, current_angle, target_angle):
    """
    Return True if the sweep crossed target_angle this frame.
    """

    previous_angle %= 360
    current_angle %= 360
    target_angle %= 360

    if previous_angle <= current_angle:
        return previous_angle <= target_angle <= current_angle

    return target_angle >= previous_angle or target_angle <= current_angle


def poll_events(tft):
    """
    Return False if the SDL window was closed.
    """

    while True:
        event = tft.poll_event()

        if not event:
            return True

        if event[0] == s3lcd.SDL_QUIT:
            return False


class Blip:
    """
    A radar target blip that moves inward after starting near the edge.
    """

    def __init__(self, max_radius):
        self.max_radius = max_radius
        self.radius = 0
        self.angle = 0
        self.age = _BLIP_FADE_FRAMES + 1
        self.move_count = 0
        self.x_scale = 0
        self.y_scale = 0

        self.reset()

    def reset(self):
        """
        Move the blip back to the outer tracker edge and hide it.
        """

        self.radius = self.max_radius - _BLIP_EDGE_MARGIN
        self.angle = random.randint(0, 359)

        radians = math.radians(self.angle - 90)
        self.x_scale = math.cos(radians)
        self.y_scale = math.sin(radians)

        self.age = _BLIP_FADE_FRAMES + 1
        self.move_count = random.randint(0, _BLIP_MOVE_EVERY - 1)

    def move(self):
        """
        Slowly move the blip toward the center.

        Return True when the blip reaches the center danger radius.
        """

        self.move_count += 1

        if self.move_count < _BLIP_MOVE_EVERY:
            return False

        self.move_count = 0
        self.radius -= 1

        return self.radius <= _BLIP_MIN_RADIUS

    def update(self, previous_sweep_angle, sweep_angle):
        """
        Move inward and make the blip visible only after the sweep passes it.

        Return True when the blip reaches the center.
        """

        reached_center = self.move()

        if sweep_crossed_angle(
            previous_sweep_angle - _BLIP_HIT_WIDTH,
            sweep_angle + _BLIP_HIT_WIDTH,
            self.angle,
        ):
            self.age = 0

        elif self.age <= _BLIP_FADE_FRAMES:
            self.age += 1

        return reached_center

    def draw(self, tft, center_x, center_y):
        """
        Draw the blip if it has been recently swept.
        """

        if self.age > _BLIP_FADE_FRAMES:
            return

        alpha_range = _BLIP_MAX_ALPHA - _BLIP_MIN_ALPHA
        alpha = _BLIP_MAX_ALPHA - self.age * alpha_range // _BLIP_FADE_FRAMES

        x = center_x + int(self.x_scale * self.radius)
        y = center_y + int(self.y_scale * self.radius)

        radius = _BLIP_RADIUS + 1 if self.age < 4 else _BLIP_RADIUS

        tft.fill_circle(x, y, radius, _BLIP_COLOR, alpha)


def create_grid(center_x, center_y, max_radius):
    """
    Precompute static tracker geometry.
    """

    rings = tuple(
        max_radius * ring // _RING_COUNT
        for ring in range(1, _RING_COUNT + 1)
    )

    ticks = []
    inner = max_radius - 8

    for tick in range(_TICK_COUNT):
        angle = tick * 360 // _TICK_COUNT

        x1, y1 = point_on_circle(center_x, center_y, inner, angle)
        x2, y2 = point_on_circle(center_x, center_y, max_radius, angle)

        if tick % 6 == 0:
            color = _GRID_BRIGHT
            alpha = 200
        else:
            color = _GRID
            alpha = 150

        ticks.append((x1, y1, x2, y2, color, alpha))

    crosshairs = (
        (
            center_x - max_radius,
            center_y,
            center_x + max_radius,
            center_y,
        ),
        (
            center_x,
            center_y - max_radius,
            center_x,
            center_y + max_radius,
        ),
    )

    sweep_trails = tuple(
        (trail * _SWEEP_TRAIL_STEP, 35 + (_SWEEP_TRAILS - trail) * 25)
        for trail in range(_SWEEP_TRAILS, 0, -1)
    )

    return rings, ticks, crosshairs, sweep_trails


def draw_grid(tft, center_x, center_y, rings, ticks, crosshairs):
    """
    Draw the static tracker grid.
    """

    for radius in rings:
        tft.arc(
            center_x,
            center_y,
            0,
            360,
            2,
            radius,
            radius,
            1,
            _GRID,
        )

    for x1, y1, x2, y2, color, alpha in ticks:
        tft.line(x1, y1, x2, y2, color, alpha)

    for x1, y1, x2, y2 in crosshairs:
        tft.line(x1, y1, x2, y2, _GRID, 130)


def draw_sweep(tft, center_x, center_y, max_radius, angle, sweep_trails):
    """
    Draw the rotating sweep as a bright line with fading trailing lines.
    """

    for angle_offset, alpha in sweep_trails:
        x, y = point_on_circle(center_x, center_y, max_radius, angle - angle_offset)
        tft.line(center_x, center_y, x, y, _SWEEP_DIM, alpha)

    x, y = point_on_circle(center_x, center_y, max_radius, angle)
    tft.line(center_x, center_y, x, y, _GRID_BRIGHT, 255)


def draw_blips(tft, center_x, center_y, blips, previous_sweep_angle, sweep_angle):
    """
    Update and draw radar blips after the sweep passes them.

    Return True if any blip reaches the center.
    """

    game_over = False

    for blip in blips:
        if blip.update(previous_sweep_angle, sweep_angle):
            game_over = True

        blip.draw(tft, center_x, center_y)

    return game_over


def draw_display(
    tft,
    center_x,
    center_y,
    max_radius,
    previous_sweep_angle,
    sweep_angle,
    blips,
    grid,
):
    """
    Draw one tracker frame.

    Return True if any blip reaches the center.
    """

    rings, ticks, crosshairs, sweep_trails = grid

    tft.fill(_BACKGROUND)

    draw_grid(tft, center_x, center_y, rings, ticks, crosshairs)
    draw_sweep(tft, center_x, center_y, max_radius, sweep_angle, sweep_trails)

    game_over = draw_blips(
        tft,
        center_x,
        center_y,
        blips,
        previous_sweep_angle,
        sweep_angle,
    )

    tft.fill_circle(center_x, center_y, 3, _GRID_BRIGHT, 255)

    return game_over


def create_game_over_text(tft):
    """
    Precompute centered game-over text positions.
    """

    line_1 = "Game Over Man!"
    line_2 = "Game Over!"

    total_height = font.HEIGHT * 2 + 4
    y1 = (tft.height() // 2 - total_height // 2) - 50
    y2 = y1 + font.HEIGHT + 4

    x1 = tft.width() // 2 - len(line_1) * font.WIDTH // 2
    x2 = tft.width() // 2 - len(line_2) * font.WIDTH // 2

    return (
        (line_1, x1, y1),
        (line_2, x2, y2),
    )


def draw_game_over(tft, crack_image, game_over_text):
    """
    Draw game-over message and cracked-screen overlay.
    """

    # Draw text first, then the transparent cracked-screen PNG over it.
    for text, x, y in game_over_text:
        tft.text(font, text, x, y, s3lcd.RED, _BACKGROUND)

    tft.png(crack_image, 0, 0)


def show_game_over(tft, crack_image, game_over_text):
    """
    Display the game-over message.
    """

    draw_game_over(tft, crack_image, game_over_text)
    tft.show()


def load_file(filename):
    """
    Load a binary file into memory.
    """

    with open(filename, "rb") as file:
        return file.read()


def wait_for_game_restart(tft):
    """
    Hold the game-over screen briefly while still polling SDL events.

    Return False if the SDL window was closed.
    """

    end_time = time.ticks_add(time.ticks_ms(), _GAME_OVER_WAIT)

    while time.ticks_diff(end_time, time.ticks_ms()) > 0:
        if not poll_events(tft):
            return False

        time.sleep_ms(_GAME_OVER_DELAY)

    return True


def main():
    """
    Run the tracker display.
    """

    tft = None

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()

        random.seed(time.ticks_ms())

        crack_image = load_file(_CRACK_IMAGE)

        width = tft.width()
        height = tft.height()

        center_x = width // 2
        center_y = height // 2
        max_radius = min(width, height) // 2 - 8

        grid = create_grid(center_x, center_y, max_radius)
        game_over_text = create_game_over_text(tft)

        while True:
            blips = [Blip(max_radius) for _ in range(_BLIP_COUNT)]
            sweep_angle = 0
            game_over = False

            while not game_over:
                if not poll_events(tft):
                    return

                previous_sweep_angle = sweep_angle
                sweep_angle = (sweep_angle + _SWEEP_STEP) % 360

                game_over = draw_display(
                    tft,
                    center_x,
                    center_y,
                    max_radius,
                    previous_sweep_angle,
                    sweep_angle,
                    blips,
                    grid,
                )

                delay_ms = tft.show(_FRAME_TIME)
                time.sleep_ms(delay_ms)

            show_game_over(tft, crack_image, game_over_text)

            if not wait_for_game_restart(tft):
                return

    finally:
        if tft is not None:
            tft.deinit()


main()
