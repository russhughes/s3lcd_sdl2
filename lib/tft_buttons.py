"""SDL2 virtual buttons helper.

This module provides a small `Buttons` helper that creates virtual
`Pin` inputs and binds them to SDL2 keyboard events. It's intended
to emulate physical buttons when running on a desktop.

Usage example:
        from tft_buttons import Buttons
        btns = Buttons()
        # Buttons use pull-ups (active low): pressed -> False
        if not btns.fire.value():
                # trigger fire action
                pass

Notes:
- Pins are configured as inputs with `Pin.PULL_UP` so the input is
    active-low (pressed == False).
- Each `Pin` has `bind_key()` called to map a keyboard key to the
    virtual input. The mapped keys are: left -> "left", right -> "right",
    fire -> "space", thrust -> "up", hyper -> "tab".
"""

from s3lcd import Pin

class Buttons:
    """Collection of virtual SDL2 buttons.

    Attributes:
        name (str): Backend name, set to "sdl2".
        left (Pin): Left button (bound to the "left" key).
        right (Pin): Right button (bound to the "right" key).
        fire (Pin): Fire button (bound to the "space" key).
        thrust (Pin): Thrust button (bound to the "up" key).
        hyper (Pin): Hyper button (bound to the "tab" key).

    The `Pin` instances are configured as inputs with pull-ups. Call
    `pin.value()` to read the state (returns `False` when pressed).
    """
    def __init__(self):
        """Initialize SDL2 virtual buttons and bind keyboard keys.

        Creates `Pin` objects for each virtual button and calls
        `bind_key()` to map them to keyboard keys when using the SDL2
        virtual input backend.
        """
        self.name = "sdl2"
        self.left = Pin(0, Pin.IN, Pin.PULL_UP)
        self.right = Pin(1, Pin.IN, Pin.PULL_UP)

        # more buttons for roids.py
        self.fire = Pin(2, Pin.IN, Pin.PULL_UP)
        self.thrust = Pin(3, Pin.IN, Pin.PULL_UP)
        self.hyper = Pin(4, Pin.IN, Pin.PULL_UP)

        self.left.bind_key("left")
        self.right.bind_key("right")
        self.fire.bind_key("space")
        self.thrust.bind_key("up")
        self.hyper.bind_key("tab")
