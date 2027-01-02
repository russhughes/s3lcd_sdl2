"""Desktop button subset for games using the virtual tft_config display."""

import time
import tft_config

# Match the bit positions returned by Display.controls() for SDL gamepads.
A, B, X, Y = 1, 2, 4, 8
VIEW, MENU, LB, RB = 16, 64, 512, 1024
UP, DOWN, LEFT, RIGHT = 2048, 4096, 8192, 16384
_KEYS = {"Return": A, "Backspace": B, "Space": X, "Y": Y, "Tab": VIEW,
         "Escape": MENU, "Q": LB, "E": RB, "Up": UP, "Down": DOWN,
         "Left": LEFT, "Right": RIGHT}
_STICK_THRESHOLD = 16000


class Gamepad:
    """Read desktop input from the most recently configured virtual device."""

    state = "ready"

    def __enter__(self):
        """Start sampling, allowing games to open the display later.

        Returns:
            The active controller.
        """
        self.buttons = self.edges = 0
        return self

    def __exit__(self, *args):
        """Release button state. The display owns the SDL controller.

        Args:
            *args: Context manager exception details.
        """
        self.buttons = self.edges = 0

    def poll(self):
        """Poll keyboard, D-pad and left stick once per game frame.

        Returns:
            True once a virtual display is available.

        Raises:
            SystemExit: The user closed the window.
        """
        display = tft_config._virtual_display
        if display is None:
            return False
        sample = display.controls()
        if sample[9]:
            raise SystemExit
        buttons, horizontal, vertical = sample[1:4]
        for key in sample[8]:
            buttons |= _KEYS.get(key, 0)
        if abs(horizontal) > _STICK_THRESHOLD:
            buttons |= LEFT if horizontal < 0 else RIGHT
        if abs(vertical) > _STICK_THRESHOLD:
            buttons |= UP if vertical < 0 else DOWN
        if not sample[10]:
            buttons = 0
        self.edges = buttons & ~self.buttons
        self.buttons = buttons
        # Yield in loops that poll while waiting for a simulation tick.
        time.sleep_ms(1)
        return True

    def pressed(self, mask):
        """Check newly pressed buttons.

        Args:
            mask: Combined button flags.

        Returns:
            True if any requested button went down.
        """
        return bool(self.edges & mask)

    def held(self, mask):
        """Check active buttons.

        Args:
            mask: Combined button flags.

        Returns:
            True if any requested button is down.
        """
        return bool(self.buttons & mask)
