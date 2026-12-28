# MicroPython S3LCD Display Driver Emulator using SDL2

<p align="center">
 <img src="docs/_images/tiny_toasters.png">
</p>

## Downloads

See the [v0.4.0 changelog](CHANGELOG.md) for the new VS Code debugger and separate standard and debug builds.

**Start debugging in VS Code** with the [Windows kit](https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.4.0/S3LCD-Windows-0.16.0.zip) or [Linux kit](https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.4.0/S3LCD-Linux-0.16.0.tar.gz). Each kit includes both interpreters, the VSIX, a launch configuration and a sample project. See the [debugger guide](https://russhughes.github.io/s3lcd_sdl2/debugger.html).

For the **full desktop package** with games and examples, download **v0.4.0** for your platform and extract the entire archive into a new directory. Keep your existing folder if it contains customized demos.

Both packages include MicroPython, s3lcd, [s3raycast](https://github.com/russhughes/s3raycast), drawing examples, Crystal Run and The Sunless Vault.

| Platform | Download | Requirements |
| --- | --- | --- |
| Linux x86-64 | [s3lcd-linux-x86_64.tar.gz](https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.4.0/s3lcd-linux-x86_64.tar.gz) | glibc 2.38 or newer, SDL2 runtime and libffi.so.8 |
| Windows x64 | [s3lcd-win64.zip](https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.4.0/s3lcd-win64.zip) | Keep the included `SDL2.dll` beside `micropython.exe`. |

[VS Code extension](https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.4.0/s3lcd-debug-0.16.0.vsix) · [Offline documentation](https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.4.0/s3lcd_sdl2-v0.4.0-docs.zip) · [Release notes and SHA-256 checksums](https://github.com/russhughes/s3lcd_sdl2/releases/tag/v0.4.0)

Download `SHA256SUMS` from the same release. On Linux, run
`sha256sum -c --ignore-missing SHA256SUMS` in the download directory.
On Windows, compare `(Get-FileHash .\s3lcd-win64.zip -Algorithm SHA256).Hash`
in PowerShell with the Windows entry. The packages include their license notices.
The optional [licenses and credits ZIP](https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.4.0/s3lcd_sdl2-v0.4.0-licenses.zip)
collects the notices in one small download.

## Online documentation

Start with the [Sphinx desktop guide](https://russhughes.github.io/s3lcd_sdl2/) to run a demo or open your first window.

[Examples and games](https://russhughes.github.io/s3lcd_sdl2/examples.html) · [API reference](https://russhughes.github.io/s3lcd_sdl2/s3lcd.html) · [Xbox and keyboard input](https://russhughes.github.io/s3lcd_sdl2/input.html) · [Module list](https://russhughes.github.io/s3lcd_sdl2/modules.html) · [Build instructions](https://russhughes.github.io/s3lcd_sdl2/building.html)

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

## VS Code debugging

Follow the [Windows and Linux installation guide](sphinx/debugger.rst) to check both interpreters, install the VSIX, run the circles demo and configure your own workspace. The [extension reference](vscode/README.md) covers expressions, breakpoints and native display controls.

Use the [S3LCD MicroPython Debugger](vscode/README.md) to set source breakpoints, step through desktop scripts and inspect or edit locals and globals in VS Code. Each platform bundle has two executables. With the S3LCD launch configuration selected, **F5** uses `micropython-debug` and **Ctrl+F5** runs the script directly with `micropython` (both have the `.exe` suffix on Windows). Game launchers use the standard interpreter.

Only the debug build includes `sys.settrace`, the S3LCD inspection and repaint helpers, `frame.f_locals` snapshots and `frame.f_setlocal` for editing live bindings while paused. The debug build applies `desktop/frame_locals.patch` to private copies of MicroPython 1.29.0 sources in the build directory.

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

## Reusing a board configuration

This section uses the current desktop build. The separate `unix/` backend in the ESP32 `s3lcd` repository provides a smaller SDL2 window for `framebuf` programs. Both import as `s3lcd`. Use `s3lcd_sdl2` for board configurations, virtual pins, image decoding and the full drawing API.

Keep the original `SPI_BUS`, `I80_BUS` or `RGB_BUS` call and pass the bus to `ESPLCD`. The desktop uses the logical size, orientation and drawing options. It ignores wiring, panel initialization commands and electrical color settings. The bus type and `dma_rows` determine the emulated DMA behavior.

```python
import s3lcd
from machine import Pin

bus = s3lcd.SPI_BUS(1, sck=5, mosi=6, dc=7, cs=9, pclk=40_000_000)
lcd = s3lcd.ESPLCD(bus, 170, 320, rotation=1, reset=8)
fire = Pin(0, Pin.IN, Pin.PULL_UP)
fire.bind_key("Space")
back = Pin(1, Pin.IN, Pin.PULL_UP)
back.bind_mouse(s3lcd.SDL_BUTTON_LEFT)
```

Call `lcd.init()` to open the 320 × 170 window. Both buttons read `0` when pressed. The packaged interpreters expose `machine.Pin` as `s3lcd.Pin` and simulate `machine.freq(hz)` at 20, 40, 80, 160 or 240 MHz without changing the host clock. The packaged `machine.SPI`, `machine.I2C` and `m5cores3` stubs let the original ESP32-S3 Box, T-RGB and M5Stack CoreS3 display configurations run unchanged.

SPI and I²C reads return zero-filled data of the requested length. Writes are discarded and `I2C.scan()` returns an empty list. The CoreS3 helper exposes `m5cores3.M5.i2c_sys_bus`. Use real hardware to test peripherals and power sequencing.

## Drawing and input

The drawing code follows s3lcd v0.12.0. It covers primitives, alpha blending, polygons, fixed and proportional fonts, vector text, bitmaps, clipped RGB565 blits, JPEG decoding and PNG input/output. SDL also supports arcs, BMP screenshots, mouse events and virtual pins.

- A writable RGB565 buffer is available at construction. For example, `framebuf.FrameBuffer(screen, 320, 170, framebuf.RGB565)` shares it. Call `init()` before presenting. Call `deinit()` to close the window.
- **Time on current builds.** `time` and `utime` use the host UTC clock with the ESP32-S3 epoch. `time.time()` returns integer seconds since 2000, and `localtime()` and `gmtime()` return eight fields. The three timestamps in `os.stat()` use the same epoch, so `time.localtime(os.stat(path)[8])` gives the UTC modification time. Use `ticks_diff()` for elapsed time across counter rollover.
- **Upgrading from v0.1.0.** A bare `show()` now returns `None`. Use `show(0)` to get an integer zero or `time.sleep_ms(screen.show(33))` to pace frames at roughly 30 FPS.
- `rotation(n)` changes the logical orientation. Odd rotations exchange width and height by default. Redraw after rotating and recreate any framebuf view with the new dimensions. The desktop window stays upright.
- `scroll()` changes pixels. `vscrdef(top, rows, bottom)` and `vscsad(first_row)` wrap only the presented rows on the next `show()`. The three region sizes must sum to the logical height.
- Choose one event API. `poll_event()` returns detailed events. `poll()` returns a key name, `"Quit"` or `None`. `controls()` returns `(name, buttons, lx, ly, rx, ry, lt, rt, keys, close, focus)`. Buttons use SDL2 GameController bit positions. Keys use SDL scancode names. The first available mapped controller connects automatically, including after unplugging. Pair Bluetooth controllers through the host OS.
- `pipeline(draw, count)` draws and presents each frame synchronously. It alternates two framebuffers for multi-frame batches, so redraw the complete frame in each callback. `scroll_dma()` uses ordinary memory and `show_scroll_dma()` presents before scrolling. For SPI, I80 and desktop displays without a bus, `dma_buffers()` reports the emulated buffer count based on `dma_rows` (default 16). Use `dma_buffers(1)` or `dma_buffers(2)` after initialization to change it. RGB displays reject `dma_buffers()`, `pipeline()`, `idle_mode()`, `reset()`, `vscrdef()` and `vscsad()`. Measure transfer timing on the board.
- `inversion_mode(True)` inverts the displayed colors. `idle_mode(True)` reduces them to eight colors. Pass `False` to disable either mode. Both take effect on the next `show()` and leave framebuffer pixels unchanged.

## Building on Linux

Install a C compiler, GNU Make 4.3 or newer, GNU patch, Python 3.8 or newer, pkg-config, SDL2 and libffi development files (Debian/Ubuntu packages `libsdl2-dev` and `libffi-dev`). Clone the three repositories side by side. Skip any checkouts you already have. Both desktop targets include s3lcd, s3raycast and framebuf.

```sh
git clone https://github.com/russhughes/s3lcd_sdl2.git
git clone --branch v1.29.0 --depth 1 https://github.com/micropython/micropython.git
git clone --branch v0.2.0 --depth 1 https://github.com/russhughes/s3raycast.git
cd s3lcd_sdl2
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

Both Make targets use `desktop/mpconfigvariant.h` and `desktop/manifest.py`. MicroPython 1.29.0 supplies the `EVERYTHING` feature preset. The shared profile adds automatic random seeding on Windows and includes the extended random functions, `framebuf`, `select.poll`, `asyncio`, scheduling, regex groups, `weakref` and `sys.getsizeof`. The manifest adds portable libraries including `colorsys`, `datetime`, `pathlib`, `struct.Struct`, `gzip`, `zlib` and `unittest`. These are MicroPython implementations with subsets of the CPython APIs. Run `help("modules")` at the prompt to list installed modules.

Linux keeps its Unix drivers for sockets, TLS, threads, FFI, terminal control and BTree. On Windows, the shared features support local tasks and timers. Network streams require a socket implementation. Pair Xbox controllers through the host OS on either platform.

Each bundle includes the SDL2 demos and their assets in `examples/`, the font sources in `modules/`, the desktop display and button helpers in `lib/` and the games in `raycast_examples/`. The s3raycast checkout supplies `desktop/package.txt`, which lists game files and the shared Windows and Linux adapters in `desktop/`. The interpreter has the fonts and helpers built in. To try an edited module without rebuilding, copy it beside the demo script.

From the extracted directory, run `./micropython -X heapsize=8m examples/hello.py` on Linux or `micropython.exe -X heapsize=8m examples/hello.py` in Windows Command Prompt. For a JPEG example, substitute `examples/jpg_tests/jpg_logo.py`.

Each target refreshes its packaged files and archive. Run `make all` to rebuild both packages and regenerate `builds/SHA256SUMS`. When upgrading, the packager saves retired `unix/` adapters under `NOTES/` and prints their location. Git ignores `builds/`. The Windows x64 build was tested under Wine with SDL dummy video. Native Windows testing is pending.

For a standalone Linux display build, use `make -C "$MP/ports/unix" BUILD=build-sdlonly USER_C_MODULES="$PWD/src"` after building mpy-cross.

The desktop and ESP32 drivers each include local copies of the pixel, line, font and polygon helpers in `src/s3lcd_*.h`. After editing those helpers, run `make check-drawing` to compare them with `../s3lcd`. Use `make check-drawing S3LCD=/path/to/s3lcd` for a different checkout. Neither build needs the other driver installed.

From the s3raycast root run the resulting interpreter with `-X heapsize=8m desktop/play.py` for The Sunless Vault or `-X heapsize=4m raycast_examples/crystal_run.py --window` for Crystal Run.

## Other builds and documentation

The [build guide](https://russhughes.github.io/s3lcd_sdl2/building.html) covers the Unix and MinGW builds. To rebuild the local HTML with Python 3.11 or newer, install the dependencies from `sphinx/requirements.txt` and run `bash sphinx/update_docs.sh`. Open `docs/index.html` to read the result.

## Licenses and credits

The driver is distributed under the [MIT License](LICENSE). Bundled code,
fonts and artwork have their own terms. See the [driver notices](licenses/driver.txt),
[runtime notices](licenses/runtime.txt), [artwork and font credits](licenses/artwork.txt)
and [documentation credits](licenses/documentation.txt). PNGenc and Mbed TLS use
[Apache 2.0](licenses/Apache-2.0.txt). The [VGA font data](fonts/bitmap/README.md)
uses [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
The [Open Font License](fonts/truetype/LICENSE_OFL.txt) covers the listed
TrueType and OpenType fonts. See also the [Hershey catalog](fonts/vector/README.md).

Keep the entire `licenses/` folder when sharing a desktop package.

## Project Status

This project is actively under development. APIs, build procedures, and functionality may change as additional features are implemented and tested.

Bug reports, testing feedback, and contributions are welcome.
