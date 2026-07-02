# MicroPython S3LCD Display Driver Emulator using SDL2


<p align="center">
 <img src="docs/_images/tiny_toasters.png">
</p>


> **Note**
>
> This project is a work in progress. It may contain bugs, and portions of the documentation may not yet reflect the current source code.

## Overview

`s3lcd_sdl2` is an SDL2-based display driver for the Unix and Windows MicroPython ports that emulates the behavior of the S3LCD display drivers used on ESP32 and ESP32-S3 hardware.

The driver is designed to be source-compatible with existing S3LCD applications, making it useful for desktop development, testing, and debugging. Most S3LCD functionality is supported; however, rotation and the hardware vertical scrolling methods `vscrdef()` and `vscsad()` are not implemented and currently perform no operation (NOP).

## Why Use s3lcd_sdl2?

Developing graphical applications directly on embedded hardware can slow development and debugging. The SDL2 emulator allows S3LCD applications to run on a desktop computer while maintaining compatibility with the target ESP32/ESP32-S3 environment.

Benefits include:

- Faster development and testing cycles
- Easier debugging using desktop tools
- No hardware required during initial development
- Cross-platform support for Windows and Unix/Linux
- Source compatibility with existing S3LCD applications

## Supported Platforms

- Windows (Visual Studio 2022)
- Unix/Linux MicroPython ports

## Supported Features

Most S3LCD drawing and display functions are supported, including:

- Window creation and display emulation
- Pixel drawing operations
- Text rendering
- Primitive graphics
- Bitmap rendering
- Color handling compatible with S3LCD applications

## Limitations

The following hardware-specific features are currently not implemented:
- `rotation()`
- `vscrdef()`
- `vscsad()`

These methods are provided for compatibility but currently perform no operation.

Hardware-specific features such as SPI timing, DMA transfers, and display-controller-specific behavior are not emulated.

## Prerequisites

### Windows

- Microsoft Visual Studio Community 2022 (64-bit)
- Desktop Development with C++ workload
- SDL2 development libraries in C:\SDL2
- Git

### Unix/Linux

- GCC or Clang toolchain
- Make
- Git
- SDL2 development libraries

## Building the Windows Port

Open either:

- **Visual Studio → Tools → Command Line → Developer Command Prompt**
- Or run:

```cmd
"%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat"
```

### Clone the Repository

```cmd
git clone https://github.com/russhughes/micropython_windows_s3lcd.git
```

### Initialize Submodules

```cmd
cd micropython_windows_s3lcd

git submodule update --init lib/micropython-lib
git submodule update --init ports/windows/s3lcd_sdl2
```

### Build mpy-cross

```cmd
cd mpy-cross
msbuild mpy-cross.vcxproj
```

### Build the Windows executable

```cmd
cd ..\ports\windows
build
```

### Executable Location

The generated executable will be located in:

```text
ports/windows/build-dev/micropython.exe
```

## Building the Unix Port

If you have bin directory in your home folder the micropython.exe file will be copied to it.

### Clone the Repositories

```bash
   $ git clone git@github.com:micropython/micropython.git
   $ git clone https://github.com/russhughes/s3lcd_sdl2.git
```

Compile the cross compiler.

```bash
  $ make -C micropython/mpy-cross
```

Change to the unix port directory, and build the executable

```bash

   $ cd micropython/ports/unix

   $ make \
       USER_C_MODULES=USER_C_MODULES=/path/to/s3lcd_sdl2/ \
       FROZEN_MANIFEST=/path/to/s3lcd_sdl2/manifest.py \
       clean submodules all
```

## Project Status

This project is actively under development. APIs, build procedures, and functionality may change as additional features are implemented and tested.

Bug reports, testing feedback, and contributions are welcome.
