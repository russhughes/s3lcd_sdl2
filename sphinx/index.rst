.. S3LCD_SDL2 documentation

S3LCD_SDL2 MicroPython Windows Port
===================================

This is a copy of the MicroPython 1.28.0 Windows port modified to use SDL2 to emulate my ESP32-S3 S3LCD display drivers.
The driver is (mostly) compatible with the S3LCD for the ESP32-S3 devices with the exception that the
rotation and the `vscrdef` and `vscsad` hardware scrolliing methods are not implemented and act as NOPs.



.. toctree::
  :maxdepth: 3

  self
  building
  s3lcd
  examples
  fonts
  utils
  genindex
