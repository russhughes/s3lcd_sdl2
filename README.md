# MicroPython S3LCD Display Driver Emulator using SDL2


<p align="center">
 <img src="docs/_images/tiny_toasters.png">
</p>


[Desktop guide](docs/index.html) · [Build instructions](docs/building.html) · [Module list](docs/modules.html) · [API reference](docs/s3lcd.html) · [Xbox and keyboard input](docs/input.html)

## Overview

`s3lcd_sdl2` is an SDL2-based display driver for the Unix and Windows MicroPython ports that emulates the behavior of the S3LCD display drivers used on ESP32 and ESP32-S3 hardware.

Use `import s3lcd` on either platform. Create a desktop window with `s3lcd.Display(width, height, scale)` or the equivalent `s3lcd.ESPLCD`. Desktop dimensions describe logical pixels. The optional integer scale enlarges the window.

## Why Use s3lcd_sdl2?

Developing graphical applications directly on embedded hardware can slow development and debugging. The SDL2 emulator allows S3LCD applications to run on a desktop computer while maintaining compatibility with the target ESP32/ESP32-S3 environment.

Benefits include:

- Faster development and testing cycles
- Easier debugging using desktop tools
- No hardware required during initial development
- Cross-platform support for Windows and Unix/Linux
- Source compatibility with existing S3LCD applications

## Supported Platforms

- Linux x86-64 with SDL2 and libffi
- Windows x64 cross-compiled with MinGW and tested under Wine

## First window

```python
import s3lcd
import time

screen = s3lcd.Display(320, 170, 2, title="MicroPython")
screen.init()
try:
    screen.fill(0x1063)
    screen.fill_circle(160, 85, 50, s3lcd.GREEN)
    screen.rect(2, 2, 316, 166, s3lcd.WHITE)
    screen.show()
    while screen.poll() not in ("Quit", "Escape"):
        time.sleep_ms(10)
finally:
    screen.deinit()
```

## Drawing and input

The drawing code follows s3lcd v0.11.0. It covers primitives, alpha blending, polygons, fixed and proportional fonts, vector text, bitmaps, clipped RGB565 blits, JPEG decoding and PNG input/output. SDL also supports arcs, BMP screenshots, mouse events and virtual pins.

- A writable RGB565 buffer is available at construction. For example, `framebuf.FrameBuffer(screen, 320, 170, framebuf.RGB565)` shares it. Call `init()` before presenting. Call `deinit()` to close the window.
- `rotation(n)` changes the logical orientation. Odd rotations exchange width and height. Redraw after rotating and recreate any framebuf view with the new dimensions. The desktop window stays upright.
- `scroll()` changes pixels. `vscrdef(top, rows, bottom)` and `vscsad(first_row)` wrap only the presented rows on the next `show()`. The three region sizes must sum to the logical height.
- Choose one event API. `poll_event()` returns detailed events. `poll()` returns a key name, `"Quit"` or `None`. `controls()` returns `(name, buttons, lx, ly, rx, ry, lt, rt, keys, close, focus)`. Buttons use SDL2 GameController bit positions. Keys use SDL scancode names. The first available mapped controller connects automatically, including after unplugging. Pair Bluetooth controllers through the host OS.
- `pipeline(draw, count)` draws and presents each frame synchronously. `scroll_dma()` uses ordinary memory and `show_scroll_dma()` presents before scrolling. There is no hardware timing simulation. Bus constructors, `dma_buffers()`, `inversion_mode()` and `idle_mode()` are hardware-specific.

## Building on Linux

Install a C compiler, GNU Make, Python 3.8 or newer, pkg-config, SDL2 and libffi development files (Debian/Ubuntu packages `libsdl2-dev` and `libffi-dev`). Place `micropython` (v1.29.0), `s3lcd_sdl2` and `s3raycast` side by side. Run from `s3lcd_sdl2`. Both desktop targets include s3lcd, s3raycast and framebuf.

```sh
MP="$PWD/../micropython"
make -C "$MP/ports/unix" submodules
make linux
./builds/s3lcd-linux-x86_64/vault
```

## Building for Windows x64 with MinGW

This path uses the same MicroPython checkout. Both targets need `lib/micropython-lib`. For a Windows-only build, initialize it with `git -C ../micropython submodule update --init lib/micropython-lib`. On Linux install the x86_64-w64-mingw32 GCC toolchain and binutils. Extract the SDL2 MinGW development archive (tested with 2.30.12) next to this checkout. The directory named by `SDL2_DIR` must contain `include/SDL2`, `lib` and `bin`.

```sh
MP="$PWD/../micropython"
SDL="$PWD/../SDL2-2.30.12/x86_64-w64-mingw32"
make windows SDL2_DIR="$SDL"
```

Run `make` or `make all` to build and package both platforms. To specify the Windows SDK for a combined build, run `make all SDL2_DIR="$SDL"`. The SDK should have `LICENSE.txt` in the parent of the target directory.

- `make linux` produces `builds/s3lcd-linux-x86_64/` and a matching `.tar.gz` archive on x86-64. Run `./vault` or `./crystal-run` from the extracted folder.
- `make windows` produces `builds/s3lcd-win64/` and `builds/s3lcd-win64.zip`. Extract the entire ZIP and open `The Sunless Vault.cmd` or `Crystal Run.cmd`. Keep `SDL2.dll` beside `micropython.exe`.

Both Make targets use `desktop/mpconfigvariant.h` and `desktop/manifest.py`. MicroPython 1.29.0 supplies the `EVERYTHING` feature preset. The shared profile adds automatic random seeding on Windows and includes the extended random functions, `framebuf`, `select.poll`, `asyncio`, scheduling, regex groups, `weakref`, `sys.settrace` and `sys.getsizeof`. The manifest adds portable libraries including `colorsys`, `datetime`, `pathlib`, `struct.Struct`, `gzip`, `zlib` and `unittest`. These are MicroPython implementations with subsets of the CPython APIs. Run `help("modules")` at the prompt to list installed modules.

Linux keeps its Unix drivers for sockets, TLS, threads, FFI, terminal control and BTree. On Windows, the shared features support local tasks and timers. Network streams require a socket implementation. Pair Xbox controllers through the host OS on either platform.

Each bundle includes the SDL2 demos and their assets in `examples/`, the font sources in `modules/`, the desktop display and button helpers in `lib/` and the games in `raycast_examples/`. The interpreter has the fonts and helpers built in. To try an edited module without rebuilding, copy it beside the demo script.

From the extracted directory, run `./micropython -X heapsize=8m examples/hello.py` on Linux or `micropython.exe -X heapsize=8m examples/hello.py` in Windows Command Prompt. For a JPEG example, substitute `examples/jpg_tests/jpg_logo.py`.

Each target refreshes the packaged files and archives. Git ignores `builds/`. The Windows x64 build was tested under Wine with SDL dummy video. Native Windows testing is pending.

For a standalone Linux display build, use `make -C "$MP/ports/unix" BUILD=build-sdlonly USER_C_MODULES="$PWD/src"` after building mpy-cross.

From the s3raycast root run the resulting interpreter with `-X heapsize=8m unix/play.py` for The Sunless Vault or `-X heapsize=4m raycast_examples/crystal_run.py --window` for Crystal Run.

## Other builds and documentation

The [build guide](sphinx/building.rst) covers the separate legacy Visual Studio fork and the shared desktop configuration. To rebuild the local HTML with Python 3.11 or newer, install the dependencies from `sphinx/requirements.txt` and run `bash sphinx/update_docs.sh`. Open `docs/index.html` to read the result.

## Project Status

This project is actively under development. APIs, build procedures, and functionality may change as additional features are implemented and tested.

Bug reports, testing feedback, and contributions are welcome.
