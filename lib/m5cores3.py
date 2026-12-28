"""Desktop companion for the M5Stack CoreS3 display configuration."""

from machine import I2C


class M5CoreS3:
    """Expose the board's system bus without configuring power or GPIO chips."""

    def __init__(self):
        """Create a desktop I2C placeholder for board setup code."""
        self.i2c_sys_bus = I2C(1)


M5 = M5CoreS3()
