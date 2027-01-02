# MicroPython S3LCD Display Driver Emulator using SDL2

<p align="center">
 <img src="docs/_images/tiny_toasters.png">
</p>

## Downloads

New in [v0.5.0](CHANGELOG.md) — try [15 virtual devices](#supported-virtual-devices) with physical scaling, pixel scaling and selectable LCD filtering.

Download **v0.5.0** for your platform and extract the entire archive into a new directory. Both downloads include the standard and debug MicroPython interpreters, S3LCD, [s3raycast](https://github.com/russhughes/s3raycast), examples, fonts, Crystal Run and The Sunless Vault.

**Debug in VS Code** with the included extension, launch configurations and circles demo. Open the extracted folder containing `demo.py` and `.vscode`, then follow `START-HERE.txt` or the [debugger guide](https://russhughes.github.io/s3lcd_sdl2/debugger.html).

| Platform | Download | Requirements |
| --- | --- | --- |
| Linux x86-64 | [s3lcd-linux-x86_64.tar.gz](https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.5.0/s3lcd-linux-x86_64.tar.gz) | glibc 2.38 or newer, SDL2 2.0.12 or newer and libffi.so.8 |
| Windows x64 | [s3lcd-win64.zip](https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.5.0/s3lcd-win64.zip) | Keep the included `SDL2.dll` beside `micropython.exe`. |

[Standalone VS Code extension](https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.5.0/s3lcd-debug-0.16.0.vsix) · [Offline documentation](https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.5.0/s3lcd_sdl2-v0.5.0-docs.zip) · [Release notes and SHA-256 checksums](https://github.com/russhughes/s3lcd_sdl2/releases/tag/v0.5.0)

Download `SHA256SUMS` from the same release. On Linux, run
`sha256sum -c --ignore-missing SHA256SUMS` in the download directory.
On Windows, compare `(Get-FileHash .\s3lcd-win64.zip -Algorithm SHA256).Hash`
in PowerShell with the Windows entry. The packages include their license notices.

## Online documentation

Start with the [Sphinx desktop guide](https://russhughes.github.io/s3lcd_sdl2/) to run a demo or open your first window.

[Examples and games](https://russhughes.github.io/s3lcd_sdl2/examples.html) · [API reference](https://russhughes.github.io/s3lcd_sdl2/s3lcd.html) · [Xbox and keyboard input](https://russhughes.github.io/s3lcd_sdl2/input.html) · [Module list](https://russhughes.github.io/s3lcd_sdl2/modules.html) · [Build instructions](https://russhughes.github.io/s3lcd_sdl2/building.html)

## Overview

`s3lcd_sdl2` is an SDL2-based display driver for the Unix and Windows MicroPython ports that emulates the behavior of the S3LCD display drivers used on ESP32 and ESP32-S3 hardware.

Use `import s3lcd` on either platform. Create a desktop window with `s3lcd.Display(width, height, scale)` or the equivalent `s3lcd.ESPLCD`. Desktop dimensions describe logical pixels. The optional integer scale enlarges the window.

[Browse all 16 virtual devices with Stick Shred screenshots](#supported-virtual-devices)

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
- Windows x64 builds cross-compiled with MinGW

An Xbox controller was tested successfully on native Windows with v0.4.0. See the [controller guide](https://russhughes.github.io/s3lcd_sdl2/input.html) for setup and a sample program.

## VS Code debugging

The VS Code debugger was tested successfully on native Windows with v0.4.0. Automated checks also covered both launch modes on headless Linux and under Wine.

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

## Virtual device registry

List the profiles compiled into the desktop interpreter without opening a window:

```sh
./micropython -c "import s3lcd; print(s3lcd.devices())"
./micropython examples/list_devices.py
```

`s3lcd.devices()` returns the compiled IDs even when a background file is
missing. The example also prints each logical resolution. The
[device catalog](docs/s3lcd.html#windows-and-buffers) includes physical dimensions.

### Supported virtual devices

Set `S3LCD_DEVICE` to an ID below to run a program on one of the 16 virtual
devices. Each screenshot shows [Stick Shred](https://github.com/russhughes/s3games/tree/main/stickshred)
running in the simulator at the same window size. Select a screenshot for
the full 1600 × 900 image or a device name for its configuration.

| Device | `S3LCD_DEVICE` | Display (pixels) | Stick Shred |
| --- | --- | --- | --- |
| [Guition ESP32-4848S040C_I](devices/esp32-4848s040c_i/device.json) | `esp32-4848s040c_i` | 480 × 480 | [<img src="images/virtual-devices/esp32-4848s040c_i.webp" alt="Stick Shred on Guition ESP32-4848S040C_I" width="256">](images/virtual-devices/esp32-4848s040c_i.webp) |
| [Espressif ESP32-S3-BOX](devices/esp32-s3-box/device.json) | `esp32-s3-box` | 320 × 240 | [<img src="images/virtual-devices/esp32-s3-box.webp" alt="Stick Shred on Espressif ESP32-S3-BOX" width="256">](images/virtual-devices/esp32-s3-box.webp) |
| [Waveshare ESP32-S3-LCD-1.28](devices/esp32-s3-lcd-1.28/device.json) | `esp32-s3-lcd-1.28` | 240 × 240 round | [<img src="images/virtual-devices/esp32-s3-lcd-1.28.webp" alt="Stick Shred on Waveshare ESP32-S3-LCD-1.28" width="256">](images/virtual-devices/esp32-s3-lcd-1.28.webp) |
| [Waveshare ESP32-S3-Touch-LCD-1.54](devices/esp32-s3-touch-lcd-1.54/device.json) | `esp32-s3-touch-lcd-1.54` | 240 × 240 | [<img src="images/virtual-devices/esp32-s3-touch-lcd-1.54.webp" alt="Stick Shred on Waveshare ESP32-S3-Touch-LCD-1.54" width="256">](images/virtual-devices/esp32-s3-touch-lcd-1.54.webp) |
| [Waveshare ESP32-S3-Touch-LCD-1.69](devices/esp32-s3-touch-lcd-1.69/device.json) | `esp32-s3-touch-lcd-1.69` | 280 × 240 | [<img src="images/virtual-devices/esp32-s3-touch-lcd-1.69.webp" alt="Stick Shred on Waveshare ESP32-S3-Touch-LCD-1.69" width="256">](images/virtual-devices/esp32-s3-touch-lcd-1.69.webp) |
| [LilyGO T-Display-S3 LCD](devices/t-display-s3/device.json) | `t-display-s3` | 320 × 170 | [<img src="images/virtual-devices/t-display-s3.webp" alt="Stick Shred on LilyGO T-Display-S3 LCD" width="256">](images/virtual-devices/t-display-s3.webp) |
| [LilyGO T-Display-S3 AMOLED](devices/t-display-s3-amoled/device.json) | `t-display-s3-amoled` | 536 × 240 | [<img src="images/virtual-devices/t-display-s3-amoled.webp" alt="Stick Shred on LilyGO T-Display-S3 AMOLED" width="256">](images/virtual-devices/t-display-s3-amoled.webp) |
| [LilyGO T-Display-S3 Pro](devices/t-display-s3-pro/device.json) | `t-display-s3-pro` | 480 × 222 | [<img src="images/virtual-devices/t-display-s3-pro.webp" alt="Stick Shred on LilyGO T-Display-S3 Pro" width="256">](images/virtual-devices/t-display-s3-pro.webp) |
| [LilyGO T-Dongle-S3](devices/t-dongle-s3/device.json) | `t-dongle-s3` | 160 × 80 | [<img src="images/virtual-devices/t-dongle-s3.webp" alt="Stick Shred on LilyGO T-Dongle-S3" width="256">](images/virtual-devices/t-dongle-s3.webp) |
| [LilyGO T-Embed](devices/t-embed/device.json) | `t-embed` | 320 × 170 | [<img src="images/virtual-devices/t-embed.webp" alt="Stick Shred on LilyGO T-Embed" width="256">](images/virtual-devices/t-embed.webp) |
| [LilyGO T-HMI](devices/t-hmi/device.json) | `t-hmi` | 320 × 240 | [<img src="images/virtual-devices/t-hmi.webp" alt="Stick Shred on LilyGO T-HMI" width="256">](images/virtual-devices/t-hmi.webp) |
| [LilyGO T-QT Pro FN4R2](devices/t-qt-pro/device.json) | `t-qt-pro` | 128 × 128 | [<img src="images/virtual-devices/t-qt-pro.webp" alt="Stick Shred on LilyGO T-QT Pro FN4R2" width="256">](images/virtual-devices/t-qt-pro.webp) |
| [LilyGO T-RGB H583](devices/t-rgb/device.json) | `t-rgb` | 480 × 480 round | [<img src="images/virtual-devices/t-rgb.webp" alt="Stick Shred on LilyGO T-RGB H583" width="256">](images/virtual-devices/t-rgb.webp) |
| [LilyGO T-Touch Bar LCD](devices/t-touch-bar/device.json) | `t-touch-bar` | 320 × 40 (dual LCD) | [<img src="images/virtual-devices/t-touch-bar.webp" alt="Stick Shred on LilyGO T-Touch Bar LCD" width="256">](images/virtual-devices/t-touch-bar.webp) |
| [LilyGO T-Track](devices/t-track/device.json) | `t-track` | 294 × 126 | [<img src="images/virtual-devices/t-track.webp" alt="Stick Shred on LilyGO T-Track" width="256">](images/virtual-devices/t-track.webp) |
| [WT32-SC01 Plus N16R2](devices/wt32-sc01-plus/device.json) | `wt32-sc01-plus` | 480 × 320 | [<img src="images/virtual-devices/wt32-sc01-plus.webp" alt="Stick Shred on WT32-SC01 Plus N16R2" width="256">](images/virtual-devices/wt32-sc01-plus.webp) |

### Adding a device

To add a landscape, square or round device, create `devices/<id>/device.json`
and its 24-bit BMP using the [T-Display-S3 manifest](devices/t-display-s3/device.json)
as a template. Use a lowercase ID, a unique list of aliases and the LCD
rectangle in scene pixels (left, top, width, height). Set `panel_mm` to
the active panel width and height in millimeters. For two identical side-by-side
LCDs, set `gap_px` to the center gap in scene pixels. Both `lcd` and `panel_mm`
exclude this gap and give the combined active width. For a square LCD, set
`shape` to `"square"`, `orientations` to `["square"]` and use a square LCD
rectangle. For a circular display use `shape` set to `"round"` with the same
square framebuffer and orientation. Set both physical dimensions to the active
diameter. Set `board` to the
hardware helper's BOARD value or null when absent. Set `wide_rotation` to
the native landscape rotation. Record the image source and confirm
redistribution permission before publishing a package.

Run `make devices` to regenerate the C registry and Sphinx table, then
rebuild the interpreter. Normal desktop builds regenerate them automatically.
Run `make check-devices` for read-only validation. Include both generated
files with the manifest so standalone module builds use the same registry.

## Live virtual devices

Extract the full desktop package and keep the `devices/` directory beside the interpreter.
The T-Display-S3 and T-Embed present a 320×170 landscape framebuffer. The T-Display-S3
uses a board photograph. The [T-Embed](devices/t-embed/device.json) uses a
render of LilyGO's enclosure with the wheel on the right. The wheel and
RGB ring are decorative. Use the keyboard or an SDL controller for input. It uses the normal SDL event loop.

From the extracted Linux package, with a compatible game in the current directory:

```sh
S3LCD_DEVICE=t-display-s3 S3LCD_SCALE=2 ./micropython -X heapsize=8m stickshred.py
```

In Windows PowerShell, use Byte Run. The Windows interpreter does not support
the `@micropython.native` decorators used by Stick Shred.

```powershell
$env:S3LCD_DEVICE = "t-display-s3"
$env:S3LCD_SCALE = "2"
.\micropython.exe -X heapsize=8m byterun.py
Remove-Item Env:S3LCD_DEVICE, Env:S3LCD_SCALE
```

Virtual devices now use physical magnification instead of a fraction of the
background image. Choose `S3LCD_SCALE=1` for life size or leave it unset
for the default 2× view. The active panel sets the size for the entire scene.
The window shrinks if needed to fit the desktop. Ordinary SDL windows retain
their integer pixel scaling.

### LCD scaling and filtering

Choose `S3LCD_SCALE=pixel` to map each game pixel to one monitor pixel
when the scene fits. The physical size then depends on monitor density.
Ctrl 0 restores the startup mode after resizing. To keep the device
life size, use `S3LCD_SCALE=1`.

| S3LCD_FILTER | LCD sampling |
| --- | --- |
| `auto` (default) | Area when shrinking, nearest for integer enlargement, linear for fractional enlargement |
| `nearest` | Select the closest source pixel |
| `linear` | Interpolate neighboring pixels |
| `area` | Average RGB565 channels by pixel coverage when shrinking, otherwise use nearest |

The board artwork uses linear filtering independently. The logical
framebuffer stays unchanged. Pass `scale="pixel"` or `filter="area"` to
`tft_config.config()` or `s3lcd.Display()` to override the environment.

```sh
S3LCD_DEVICE=esp32-s3-touch-lcd-1.54 S3LCD_SCALE=pixel ./micropython -X heapsize=8m stickshred.py
S3LCD_DEVICE=esp32-s3-touch-lcd-1.54 S3LCD_SCALE=1 S3LCD_FILTER=area ./micropython -X heapsize=8m stickshred.py
```

The simulator uses SDL monitor density on Linux and raw monitor DPI on
Windows. If detection fails it warns and assumes 96 DPI. To calibrate it,
set `S3LCD_DPI` to the monitor's horizontal pixel count times 25.4 divided
by its visible width in millimeters. For example, use `S3LCD_DPI=141.77`
for 1920 pixels across 344 mm. After moving the window to another display,
press Ctrl 0 to apply that display's density.

The AMOLED profile uses [LilyGO’s documented 44.22 × 19.8 mm active area](https://lilygo.cc/products/t-display-s3-amoled).
The three other T-Display and T-Embed profiles estimate active dimensions from resolution and the
published diagonals of the [T-Display-S3](https://lilygo.cc/products/t-display-s3),
[T-Embed](https://lilygo.cc/products/t-embed) and
[T-Display-S3 Pro](https://lilygo.cc/products/t-display-s3-pro).

Drag the window
edges to resize. The scene keeps its proportions and centers in the window.
Press F11 to toggle fullscreen. In windowed mode, Ctrl + and Ctrl − adjust
the scale by 0.25 and Ctrl 0 restores the startup scale. The logical panel
stays at the selected device’s native resolution.

The [T-Display-S3 AMOLED](devices/t-display-s3-amoled/device.json) uses the
1.91-inch board layout with a 536×240 landscape framebuffer. The two buttons
beside the USB-C connector are decorative. Use the keyboard or an SDL controller.

```sh
S3LCD_DEVICE=t-display-s3-amoled S3LCD_SCALE=1 ./micropython -X heapsize=8m stickshred.py
```

The [T-Display-S3 Pro](devices/t-display-s3-pro/device.json) uses a 480×222
landscape framebuffer and a modeled white enclosure. Use keyboard or SDL
controller input. The touch panel and home button are decorative.

```sh
S3LCD_DEVICE=t-display-s3-pro S3LCD_SCALE=2 ./micropython -X heapsize=8m stickshred.py
```

The [LilyGO T-Dongle-S3](devices/t-dongle-s3/device.json) opens in landscape
at 160 × 80 with the USB-A extension cable on the right. The clear shell follows
[LilyGO’s product drawings](https://github.com/Xinyuan-LilyGO/documentation/blob/master/en/products/t-dongle-series/t-dongle-s3/index.md). The estimated active area is
21.81 × 10.905 mm, based on the 0.96-inch diagonal and a 2:1 aspect ratio.
Use a keyboard or SDL controller. For a larger view, try 2× physical scale.

```sh
S3LCD_DEVICE=t-dongle-s3 S3LCD_SCALE=2 ./micropython -X heapsize=8m stickshred.py
```

The [LilyGO T-RGB H583](devices/t-rgb/device.json) uses the
[2.1-inch Half Circle variant](https://lilygo.cc/products/t-rgb?variant=42407295877301).
Select `t-rgb` or `t-rgb-h583`. Games draw into a 480 × 480 framebuffer.
The bezel hides the corners and the mouse reports (-1, -1) outside the circle.
Physical scaling estimates the active diameter at 53.34 mm from the nominal
2.1-inch display size.

```sh
S3LCD_DEVICE=t-rgb S3LCD_SCALE=1.0 ./micropython -X heapsize=8m stickshred.py
```

The [LilyGO T-Touch Bar LCD](devices/t-touch-bar/device.json) presents one
320 × 40 framebuffer across two 160 × 40 GC9D01N panels. The left LCD shows
columns 0–159 and the right shows 160–319. The center gap ignores mouse
input. Physical scaling estimates each panel at 24.396 × 6.099 mm from
[LilyGO’s 0.99-inch diagonal](https://github.com/Xinyuan-LilyGO/T-Touch_Bar/blob/85c418abc47400be284a86de2a5c631a577dcd79/image/T-TouchBar_EN-1.jpg).

```sh
S3LCD_DEVICE=t-touch-bar S3LCD_SCALE=1.0 ./micropython -X heapsize=8m stickshred.py
```

The [LilyGO T-Track](devices/t-track/device.json) opens at 294 × 126 in
landscape. Physical scaling uses [LilyGO’s documented 25.578 × 10.962 mm active area](https://lilygo.cc/products/t-track)
for the JD9613 AMOLED. The trackball and reset button are decorative.
Use a keyboard or SDL controller for game input.

```sh
S3LCD_DEVICE=t-track S3LCD_SCALE=1.0 ./micropython -X heapsize=8m stickshred.py
```

The [LilyGO T-QT Pro FN4R2](devices/t-qt-pro/device.json) has a 128 × 128
GC9107 display. Physical scaling uses [LilyGO’s 15.2064 × 15.2064 mm active area](https://github.com/Xinyuan-LilyGO/T-QT/blob/230f0c0ea7677fdde29ca7a49a419dbf597e6b3e/image/specifications_en.jpg).
Select `t-qt-pro` or its alias `t-qt-pro-fn4r2`. Use a keyboard or controller
for input. The pictured buttons are decorative. For one host pixel per LCD
pixel, run Stick Shred with the following settings.

```sh
S3LCD_DEVICE=t-qt-pro S3LCD_SCALE=pixel ./micropython -X heapsize=8m stickshred.py
```

The [Waveshare ESP32-S3-LCD-1.28](devices/esp32-s3-lcd-1.28/device.json)
uses the round 240 × 240 GC9A01 LCD with a
[32.4 mm active diameter](https://docs.waveshare.com/ESP32-S3-LCD-1.28).
Select `esp32-s3-lcd-1.28` or its hardware configuration alias `gc9a01`.
Both set `tft_config.BOARD` to `esp32-s3-lcd-1.28` so games can select
the circular layout. The USB-C connector faces down at rotation 0.

```sh
S3LCD_DEVICE=esp32-s3-lcd-1.28 S3LCD_SCALE=1 ./micropython -X heapsize=8m stickshred.py
```

The [Waveshare ESP32-S3-Touch-LCD-1.54](devices/esp32-s3-touch-lcd-1.54/device.json)
uses a 240×240 framebuffer. Both `WIDE` and `TALL` are 0. Physical scaling
uses [Waveshare’s 27.72 × 27.72 mm active area](https://www.waveshare.com/esp32-s3-lcd-1.54.htm?sku=33866).
The three buttons are decorative. Use SDL mouse events for pointer input.
The CST816 touch controller is not emulated.

```sh
S3LCD_DEVICE=esp32-s3-touch-lcd-1.54 S3LCD_SCALE=1 ./micropython -X heapsize=8m stickshred.py
```

The [Guition ESP32-4848S040C_I](devices/esp32-4848s040c_i/device.json) uses
a 480×480 square framebuffer. Physical scaling uses
[Guition’s 71.8 × 70.2 mm active area](https://www.guition.com/esp32-display-module/esphome-screen)
with uniform scaling to keep pixels square. The desktop helper accepts the
board’s RGB clock and buffering options for compatibility. Like the T-RGB,
this profile uses `RGB_BUS`. Use `show()` to present frames. SPI and I80
methods such as `pipeline()` and `dma_buffers()` are unavailable on RGB. Use mouse events for pointer input.

```sh
S3LCD_DEVICE=esp32-4848s040c_i S3LCD_SCALE=1 ./micropython -X heapsize=8m stickshred.py
```

The [Espressif ESP32-S3-BOX](devices/esp32-s3-box/device.json) uses the
original white shell without the dock. The LCD is 320×240 at rotation 0.
Its estimated 48.77 × 36.58 mm active area comes from
[Espressif’s 2.4-inch specification](https://github.com/espressif/esp-box/blob/master/docs/_static/_table/specs_for_box.png).
The configuration directory name `esp32_s3_box` is also accepted.
The side buttons and home ring are decorative. Use SDL mouse events
for pointer input. This profile covers the original BOX only.

```sh
S3LCD_DEVICE=esp32-s3-box S3LCD_SCALE=1 ./micropython -X heapsize=8m stickshred.py
```

The [WT32-SC01 Plus N16R2](devices/wt32-sc01-plus/device.json) uses a
480×320 landscape framebuffer. The scene uses the 92 × 60 mm body and
74.04 × 49.56 mm display opening from [Wireless-Tag’s drawing](https://img03.71360.com/w3/77q677/20241031/bf724a7a164740edb1896e09c5ea50d5.pdf#page=11).
Mouse events map to panel pixels. The FT6336 touch controller is not emulated.

```sh
S3LCD_DEVICE=wt32-sc01-plus S3LCD_SCALE=1 ./micropython -X heapsize=8m stickshred.py
```

The [LilyGO T-HMI](devices/t-hmi/device.json) uses a 320×240 landscape
framebuffer at rotation 1. The model follows
[LilyGO’s PCB drawing](https://github.com/Xinyuan-LilyGO/T-HMI/blob/master/3D/HMI.dxf).
The 2.8-inch diagonal gives an estimated 56.90 × 42.67 mm active area.
Use the keyboard, an SDL controller or mouse events. The physical switches
are decorative and the XPT2046 touch controller is not emulated.

```sh
S3LCD_DEVICE=t-hmi S3LCD_SCALE=1 ./micropython -X heapsize=8m stickshred.py
```

For the T-Embed, set `S3LCD_DEVICE=t-embed` or select it in code with
`tft_config.config(device="t-embed", scale=1.0)`. For example, on Linux:

```sh
S3LCD_DEVICE=t-embed S3LCD_SCALE=2 ./micropython -X heapsize=8m stickshred.py
```

The same commands work with `byterun.py`. Both games use the desktop
`tft_config` and `s3pad` helpers. Use Enter for A, Backspace for B,
Space for X, Y for Y, arrows to steer, Q/E for the bumpers, Escape for
Menu and Tab for View. A local module beside a script can override a
frozen helper. Leave hardware-only drivers out of the game directory.

To select a device in code, use `s3lcd.Display(320, 170, device="t-display-s3", scale=1.0)`
or `tft_config.config(device="t-display-s3", scale=1.0)`. Pass `device=None` to bypass
the environment for a single display. A successful virtual selection through
`tft_config.config()` updates `tft_config.BOARD`, `WIDE` and `TALL`.
Call `tft_config.deinit(lcd)` to close that specific virtual display.
Closing the latest one restores the startup board settings.

Without a selection the desktop
opens the usual LCD window. See the [API guide](sphinx/s3lcd.rst) for
dimensions, input and snapshot behavior.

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

Install a C compiler, GNU Make 4.3 or newer, GNU patch, Python 3.8 or newer, pkg-config, SDL2 2.0.12 or newer and libffi development files (Debian/Ubuntu packages `libsdl2-dev` and `libffi-dev`). Clone the three repositories side by side. Skip any checkouts you already have. Both desktop targets include s3lcd, s3raycast and framebuf.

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

Both platform targets build and include the VSIX. Run `make vscode` to package just the extension. Each target refreshes its packaged files and archive. Run `make all` to rebuild both packages and regenerate `builds/SHA256SUMS`. When upgrading, the packager saves retired `unix/` adapters under `NOTES/` and prints their location. Git ignores `builds/`.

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
