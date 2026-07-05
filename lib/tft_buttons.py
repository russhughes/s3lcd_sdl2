""" SDL2 buttons
"""
import s3lcd

class Buttons:
    def __init__(self):
        self.name = "sdl2"
        self.left = s3lcd.Pin(0, s3lcd.Pin.IN, s3lcd.Pin.PULL_UP)
        self.right = s3lcd.Pin(1, s3lcd.Pin.IN, s3lcd.Pin.PULL_UP)
        # need more buttons for roids.py
        self.fire = s3lcd.Pin(2, s3lcd.Pin.IN, s3lcd.Pin.PULL_UP)
        self.thrust = s3lcd.Pin(3, s3lcd.Pin.IN, s3lcd.Pin.PULL_UP)
        self.hyper = s3lcd.Pin(4, s3lcd.Pin.IN, s3lcd.Pin.PULL_UP)

        self.left.bind_key("left")
        self.right.bind_key("right")
        self.fire.bind_key("space")
        self.thrust.bind_key("up")
        self.hyper.bind_key("tab")
