# MicroPython S3LCD display driver emulator using SDL2

****Warning:**** This is a work in progress may contain bugs or incorrect documentation that has not been updated to match the current source code.

## Overview

s3lcd_sdl2 is an SDL2-based display driver for the Unix and Windows MicroPython ports that emulates the behavior of [S3LCD display drivers](https://github.com/russhughes/s3lcd) used on ESP32 and ESP32-S3 hardware.

The driver is designed to be source-compatible with existing S3LCD applications, making it useful for desktop development, testing, and debugging. Most S3LCD functionality is supported; however, the hardware vertical scrolling methods `vscrdef()` and `vscsad()` are not implemented and these methods are implemented as no-operations (NOPs).

