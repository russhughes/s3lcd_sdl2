Virtual devices
===============

Choose a board to see its Stick Shred screenshot, hardware configuration
and a runnable MicroPython example. Each profile matches a board physically
tested with the ESP32 s3lcd library. The simulator reproduces the display
layout and desktop controls. Test bus timing and peripherals on hardware.

Virtual devices are included in both v0.6.0 desktop packages.
Set ``S3LCD_DEVICE=esp32-s3-touch-lcd-1.69`` to try the new Waveshare
profile. Its rounded corners mask both the display and pointer input
while preserving the full 280 × 240 landscape framebuffer.
Keep the ``devices`` folder beside the executable.
Run ``import s3lcd; print(s3lcd.devices())`` at the REPL to check which
IDs your build supports.

.. include:: device_catalog.inc

.. toctree::
   :hidden:
   :glob:

   devices/*

Choose a scale
--------------

* Set ``S3LCD_SCALE=1`` to compare the active panel with hardware.
  The default is 2. Fractional values from 0.1 to 16 are supported.
* Set ``S3LCD_DPI`` to your monitor's measured pixels per inch if the
  physical size is off. The fallback is 96 DPI.
* Set ``S3LCD_SCALE=pixel`` to inspect fine text at one host pixel per
  LCD pixel. The scene shrinks if it cannot fit on the desktop.
* Leave ``S3LCD_FILTER=auto`` for area averaging when shrinking, nearest
  sampling at integer enlargement and linear interpolation otherwise.
  Force ``area``, ``nearest`` or ``linear`` to compare the results.

Use Ctrl + and Ctrl − to resize, Ctrl 0 to reset and F11 for fullscreen.
See :doc:`s3lcd` for keyword overrides and display initialization.

Controls and game checks
------------------------

Use the keyboard or an SDL controller, including an Xbox controller.
The illustrated controls are decorative. ``get_mouse()`` reports LCD
coordinates and returns (-1, -1) outside the visible panel. See :doc:`input`.

Game checks refer to Linux runs. Windows builds were smoke-tested under
Wine. Stick Shred uses ``@micropython.native``, which the packaged Windows
interpreter does not support.

Add a device
------------

Start with a physically tested s3lcd configuration. Add the manifest and
background under ``devices/<id>/``, a Stick Shred screenshot under
``images/virtual-devices/<id>.webp`` and hardware notes in
``sphinx/devices/<id>.inc``. Follow the T-Display-S3 files for examples.
Run ``make devices`` to regenerate the registry, catalog and pages.
Run ``make check-devices`` to detect stale generated content and
``make docs`` to rebuild the HTML with Sphinx.
