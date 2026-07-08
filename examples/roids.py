"""
roids.py
========

    Asteroids style game demo using polygons.

"""

import math
import random
import time

import s3lcd
import tft_buttons as Buttons
import tft_config

from micropython import const

FRAME_TIME = const(33)

PRESSED = const(0)

SHIP_RADIUS = const(7)
SHIP_ACCEL_FRAME = 0.3
SHIP_DRAG_FRAME = 0.0025
SHIP_MAX_VELOCITY = 4.0

MISSILE_VELOCITY = const(8)
MISSILE_MAX = const(8)
MISSILE_LIFE = const(30)
MISSILE_RATE = const(200)

BACKGROUND = s3lcd.BLACK
FOREGROUND = s3lcd.WHITE

SHIP_POLY = (
    (-7, -7),
    (7, 0),
    (-7, 7),
    (-3, 0),
    (-7, -7),
)

MISSILE_POLY = (
    (-1, -1),
    (1, -1),
    (1, 1),
    (-1, 1),
    (-1, -1),
)

EXPLOSION_POLY = (
    (-4, -4),
    (-4, 4),
    (4, 4),
    (4, -4),
    (-4, -4),
)

ROID_POLY = (
    (-5, -15),
    (-2, -13),
    (11, -14),
    (15, -7),
    (14, 0),
    (16, 5),
    (11, 16),
    (7, 16),
    (-7, 14),
    (-14, 7),
    (-13, 1),
    (-14, -8),
    (-11, -15),
    (-5, -15),
)

ROID_RADIUS = (5, 10, 16)
ROID_SCALE = (0.33, 0.66, 1.0)


def is_pressed(button):
    """
    Return True if the button exists and is pressed.
    """

    return button and button.value() == PRESSED


def main():
    """
    Game on.
    """

    tft = None

    class Poly:
        """
        Keep track of a polygon-based sprite.
        """

        def __init__(
            self,
            polygon,
            x=None,
            y=None,
            v_x=None,
            v_y=None,
            angle=None,
            spin=None,
            scale=None,
            radius=None,
            max_velocity=10,
            counter=0,
        ):
            if scale is None:
                self.polygon = polygon
            else:
                self.polygon = [
                    (int(scale * point[0]), int(scale * point[1])) for point in polygon
                ]

            self.x = random.randint(0, width) if x is None else x
            self.y = random.randint(0, height) if y is None else y

            self.angle = 0.0 if angle is None else angle
            self.spin = random.randint(-3, 3) / 32 if spin is None else spin

            if v_x is None:
                self.velocity_x = random.uniform(0.50, 0.99) * 4 - 2 + 0.75
            else:
                self.velocity_x = v_x

            if v_y is None:
                self.velocity_y = random.uniform(0.50, 0.99) * 4 - 2 + 0.75
            else:
                self.velocity_y = v_y

            self.radius = radius
            self.max_velocity = max_velocity
            self.counter = counter

        def rotate(self, radians):
            """
            Rotate polygon in radians.
            """

            self.angle += radians

            if self.angle > rad_max:
                self.angle = 0.0
            elif self.angle < 0.0:
                self.angle = rad_max

        def move(self):
            """
            Rotate and move polygon by its velocity.
            """

            if self.spin:
                self.rotate(self.spin)

            self.x += int(self.velocity_x)
            self.y += int(self.velocity_y)

            self.x %= width
            self.y %= height

        def draw(self, color):
            """
            Draw the polygon.
            """

            tft.polygon(
                self.polygon,
                self.x,
                self.y,
                color,
                255,
                self.angle,
                0,
                0,
            )

        def collision(self, poly):
            """
            Detect collisions using overlapping radii.
            """

            dx = self.x - poly.x
            dy = self.y - poly.y
            radius_sum = self.radius + poly.radius

            return dx * dx + dy * dy < radius_sum * radius_sum

    def create_roid(size, x=None, y=None, v_x=None, v_y=None):
        """
        Create a new asteroid.
        """

        return Poly(
            ROID_POLY,
            x=x,
            y=y,
            v_x=v_x,
            v_y=v_y,
            scale=ROID_SCALE[size],
            radius=ROID_RADIUS[size],
            counter=size,
        )

    def update_missiles():
        """
        Update active missiles and handle asteroid hits.
        """

        for missile_index in range(len(missiles) - 1, -1, -1):
            missile = missiles[missile_index]

            missile.draw(BACKGROUND)

            if missile.counter <= 0:
                missiles.pop(missile_index)
                continue

            missile.move()

            hit = False

            for roid_index in range(len(roids) - 1, -1, -1):
                roid = roids[roid_index]

                if not missile.collision(roid):
                    continue

                roid.draw(BACKGROUND)

                if roid.counter > 0:
                    next_size = roid.counter - 1

                    roids.append(
                        create_roid(
                            next_size,
                            x=roid.x,
                            y=roid.y,
                            v_x=roid.velocity_x,
                            v_y=roid.velocity_y,
                        )
                    )

                    roids.append(
                        create_roid(
                            next_size,
                            x=roid.x,
                            y=roid.y,
                            v_x=-roid.velocity_x,
                            v_y=-roid.velocity_y,
                        )
                    )

                roids.pop(roid_index)
                hit = True
                break

            if hit:
                missiles.pop(missile_index)
                continue

            missile.draw(FOREGROUND)
            missile.counter -= 1

    def update_ship():
        """
        Update ship velocity and draw the ship.
        """

        ship.velocity_x -= ship.velocity_x * ship_drag_frame
        ship.velocity_y -= ship.velocity_y * ship_drag_frame

        if ship.velocity_x > ship.max_velocity:
            ship.velocity_x = ship.max_velocity
        elif ship.velocity_x < -ship.max_velocity:
            ship.velocity_x = -ship.max_velocity

        if ship.velocity_y > ship.max_velocity:
            ship.velocity_y = ship.max_velocity
        elif ship.velocity_y < -ship.max_velocity:
            ship.velocity_y = -ship.max_velocity

        if abs(ship.velocity_x) < 0.1:
            ship.velocity_x = 0.0

        if abs(ship.velocity_y) < 0.1:
            ship.velocity_y = 0.0

        ship.move()
        ship.draw(FOREGROUND)

    def update_roids():
        """
        Update asteroid positions and handle ship collisions.

        Return True if the ship was not hit.
        """

        not_hit = True

        for roid in roids:
            roid.draw(BACKGROUND)
            roid.move()
            roid.draw(FOREGROUND)

            if roid.collision(ship):
                ship.draw(BACKGROUND)
                ship.velocity_x = 0.0
                ship.velocity_y = 0.0
                not_hit = False

        return not_hit

    def explode_ship():
        """
        Draw the ship explosion.

        Return True when the explosion is finished.
        """

        ship.counter += 1

        if ship.counter % 2 == 0:
            tft.polygon(EXPLOSION_POLY, ship.x, ship.y, BACKGROUND, 255, 0.785398)
            tft.polygon(EXPLOSION_POLY, ship.x, ship.y, FOREGROUND)
        else:
            tft.polygon(EXPLOSION_POLY, ship.x, ship.y, FOREGROUND, 255, 0.785398)
            tft.polygon(EXPLOSION_POLY, ship.x, ship.y, BACKGROUND)

        if ship.counter <= 25:
            return False

        tft.polygon(EXPLOSION_POLY, ship.x, ship.y, BACKGROUND)

        ship.x = width >> 1
        ship.y = height >> 1
        ship.counter = 0

        return True

    try:
        tft = tft_config.config(tft_config.WIDE)
        tft.init()
        tft.fill(BACKGROUND)

        buttons = Buttons.Buttons()

        random.seed(time.ticks_ms())

        width = tft.width()
        height = tft.height()
        rad_max = 2 * math.pi

        ship_alive = True
        ship_rad_frame = rad_max / 32
        ship_drag_frame = SHIP_DRAG_FRAME

        ship = Poly(
            SHIP_POLY,
            x=width >> 1,
            y=height >> 1,
            v_x=0,
            v_y=0,
            radius=SHIP_RADIUS,
            spin=0.0,
            max_velocity=SHIP_MAX_VELOCITY,
        )

        roids = []
        missiles = []

        missile_last = time.ticks_ms()

        while True:
            frame_start = time.ticks_ms()

            if not roids:
                roids.append(create_roid(2))
                roids.append(create_roid(2))

            update_missiles()

            ship.draw(BACKGROUND)

            if ship_alive:
                if is_pressed(buttons.left):
                    ship.rotate(-ship_rad_frame)

                if is_pressed(buttons.right):
                    ship.rotate(ship_rad_frame)

                if is_pressed(buttons.hyper):
                    diameter = ship.radius * 2

                    ship.x = random.randint(diameter, width - diameter)
                    ship.y = random.randint(diameter, height - diameter)

                    ship.velocity_x = 0.0
                    ship.velocity_y = 0.0

                if is_pressed(buttons.thrust):
                    ship.velocity_x += math.cos(ship.angle) * SHIP_ACCEL_FRAME
                    ship.velocity_y += math.sin(ship.angle) * SHIP_ACCEL_FRAME

                if is_pressed(buttons.fire) and len(missiles) < MISSILE_MAX:
                    if time.ticks_diff(frame_start, missile_last) > MISSILE_RATE:
                        missiles.append(
                            Poly(
                                MISSILE_POLY,
                                x=ship.x,
                                y=ship.y,
                                v_x=math.cos(ship.angle) * MISSILE_VELOCITY,
                                v_y=math.sin(ship.angle) * MISSILE_VELOCITY,
                                angle=ship.angle,
                                radius=1,
                                spin=0.0,
                                counter=MISSILE_LIFE,
                                max_velocity=MISSILE_VELOCITY,
                            )
                        )

                        missile_last = frame_start

                update_ship()

            else:
                ship_alive = explode_ship()

            not_hit = update_roids()

            if ship_alive:
                ship_alive = not_hit

            time.sleep_ms(tft.show(FRAME_TIME))

    finally:
        if tft is not None:
            tft.deinit()


main()
