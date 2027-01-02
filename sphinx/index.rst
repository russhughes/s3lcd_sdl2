s3lcd on the desktop
====================

Draw into an RGB565 framebuffer from MicroPython and view the result in
an SDL2 window. The Linux and Windows packages include the display driver,
fonts, controller input, graphical examples and two playable games.
Explore :doc:`virtual_devices` for 15 board profiles and runnable examples.

**Download v0.5.0** for
`Linux x86-64 (tar.gz) <https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.5.0/s3lcd-linux-x86_64.tar.gz>`_
or `Windows x64 (ZIP) <https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.5.0/s3lcd-win64.zip>`_.
Find the checksums and release notes on the
`v0.5.0 release page <https://github.com/russhughes/s3lcd_sdl2/releases/tag/v0.5.0>`_.

.. note::

   Extract the v0.5.0 package into a new directory. Both platforms include
   standard and debug interpreters, the VS Code extension, launch settings
   and a circles demo. See :doc:`debugger` for a walkthrough.
   When upgrading from versions before v0.2.0, replace any use of the integer result from ``show()``
   with ``show(0)``. A bare ``show()`` now returns ``None``.

.. figure:: _static/tiny_toasters.png
   :align: center
   :alt: Flying toasters rendered by the desktop display driver

Run a demo
----------

Extract the complete archive. Run these commands from the extracted folder
using the bundled interpreter. No separate Python installation is required.

**Linux x86-64** needs the SDL2 runtime and libffi. The current package
was tested on Ubuntu 24.04 and requires glibc 2.38 or newer and libffi.so.8.

.. code-block:: sh

   ./micropython -X heapsize=8m examples/hello.py

**Windows x64** needs the supplied SDL2.dll beside micropython.exe.
Open Command Prompt in the extracted folder.

.. code-block:: bat

   micropython.exe -X heapsize=8m examples/hello.py

Click the window to focus it. Close it to stop the demo. To play a game,
see :doc:`examples`. To compile the packages, see :doc:`building` for
Linux and MinGW instructions. See :doc:`debugger` to install the VS Code
extension and step through a script on Windows or Linux.

Your first window
-----------------

Save this as ``circle.py`` beside the interpreter and run it in place of
``examples/hello.py``. The logical image is 320 × 170 pixels. The window
displays it at twice that size.

.. code-block:: python

   import s3lcd
   import time

   lcd = s3lcd.Display(320, 170, 2, title="First window")
   lcd.init()
   try:
       lcd.poll()  # Start manual event handling.
       lcd.fill(0x1063)
       lcd.fill_circle(160, 85, 50, s3lcd.GREEN)
       lcd.rect(2, 2, 316, 166, s3lcd.WHITE)
       lcd.show()
       while lcd.poll() not in ("Quit", "Escape"):
           time.sleep_ms(10)
   finally:
       lcd.deinit()

Moving between desktop and board
--------------------------------

For a physical display, use the
`s3lcd ESP32-S3 guide <https://russhughes.github.io/s3lcd/>`_
to choose firmware and configure your board.

Choose **s3lcd_sdl2** to reuse board configurations, image decoders,
virtual pins and the full drawing API. The separate **s3lcd/unix**
backend in the ESP32 repository provides a smaller SDL2 window with
basic drawing, keyboard and controller input for ``framebuf`` programs.
Both use the module name ``s3lcd``. Build one backend per interpreter.

Keep drawing code in one place and create the display in a platform-specific
configuration module. Both platforms use ``import s3lcd``. Desktop rotation
changes the logical orientation and scrolling can be applied at presentation.
The desktop accepts the same LCD bus constructors and runs DMA and
pipeline methods synchronously. See :doc:`s3lcd` for board configuration
options and :doc:`input` for virtual pins. Measure transfer timing and
tearing on the target display.

.. toctree::
   :maxdepth: 2
   :caption: Desktop guide

   building
   debugger
   modules
   examples
   configs
   virtual_devices
   s3lcd
   input
   fonts
   utils

* :ref:`genindex`
* :ref:`search`
