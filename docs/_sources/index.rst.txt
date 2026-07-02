.. S3LCD_SDL2 documentation

MicroPython S3LCD Display Emulator
==================================

|

.. figure:: _static/tiny_toasters.png
   :align: center

|
|

   **Note**

   This project is a work in progress. It may contain bugs, and portions
   of the documentation may not yet reflect the current source code.

Overview
--------

``s3lcd_sdl2`` is an SDL2-based display driver for the Unix and Windows
MicroPython ports that emulates the behavior of the S3LCD display
drivers used on ESP32 and ESP32-S3 hardware.

The driver is designed to be source-compatible with existing S3LCD
applications, making it useful for desktop development, testing, and
debugging. Most S3LCD functionality is supported; however, some features
like rotations and the hardware vertical scrolling methods ``vscrdef()``
and ``vscsad()`` are not implemented and currently perform no operation (NOP).

Why Use s3lcd_sdl2?
-------------------

Developing graphical applications directly on embedded hardware can slow
down development and debugging. The SDL2 emulator allows S3LCD applications
to run on a desktop computer while maintaining compatibility with the
target ESP32/ESP32-S3 environment.

Benefits include:

-  Faster development and testing cycles
-  Easier debugging using standard desktop tools
-  No physical hardware required during initial development
-  Cross-platform support for Windows and Unix/Linux
-  Source compatibility with existing S3LCD applications

Supported Platforms
-------------------

-  Windows port (using Visual Studio 2022)
-  Unix/Linux port

Supported Features
------------------

Most S3LCD drawing and display functions are supported, including:

-  Window creation and display emulation
-  Pixel drawing operations
-  Text rendering
-  Primitive graphics
-  Bitmap rendering
-  Color handling compatible with S3LCD applications

Limitations
-----------

The following hardware-specific features are currently not implemented:
- ``rotations``
-  ``vscrdef()``
-  ``vscsad()``

These methods are provided for compatibility but currently perform no
operation.

Note that complex, hardware-specific behaviors such as SPI timing, DMA
transfers, and display-controller-specific nuances are not emulated.

Prerequisites
-------------

Windows
~~~~~~~

-  Microsoft Visual Studio Community 2022 (64-bit)
-  Desktop Development with C++ workload
-  SDL2 development libraries located in `C:\\SDL2`
-  Git

Unix/Linux
~~~~~~~~~~

-  GCC or Clang toolchain
-  SDL2 development libraries
-  Git


.. toctree::
  :maxdepth: 3
  :hidden:

  self
  building
  s3lcd
  examples
  fonts
  utils
  genindex

