# s3lcd_sdl2 changelog

## v0.6.0

- Add the Waveshare ESP32-S3-Touch-LCD-1.69 as the 16th virtual device
  on Linux and Windows. Select it with `S3LCD_DEVICE=esp32-s3-touch-lcd-1.69`.
- Clip rounded display corners and ignore pointer input outside the visible
  panel without changing the logical framebuffer dimensions.
- Include the board guide, Stick Shred screenshot and artwork notices.

## v0.5.0

- Add 15 virtual devices to the Linux and Windows packages. Choose a board
  with `S3LCD_DEVICE` or the `device` keyword. Leave the selection unset
  to keep the plain LCD window.
- Discover compiled profiles with `s3lcd.devices()` and query their logical
  dimensions with `s3lcd.device_info()`.
- Support fractional and physical scaling, native LCD pixel scale,
  monitor DPI overrides and automatic, nearest, linear and area filtering.
- Map mouse input to the visible LCD, including round panels and the
  T-Touch Bar's two displays. Retain keyboard and controller support.
- Match RGB display setup and cleanup behavior in the desktop board helper.
- Include individual device guides, Stick Shred screenshots, artwork sources
  and license notices. Keep the `devices/` directory beside the executables.

## v0.4.0

- Ship separate standard and debug MicroPython 1.29.0 executables on Linux
  and Windows. Normal runs omit tracing and local-variable metadata.
- Add the S3LCD VS Code debugger 0.16.0. F5 selects the debug build and
  Ctrl+F5 selects the standard build.
- Support stepping, conditional breakpoints, hit counts, exception stops,
  logpoints, editable variables, Watch and Debug Console assignments.
- Add optional SDL repainting while paused, disabled by default.
- Include the VSIX, launch configurations, circles demo and debugger guide in both desktop packages.

- Include third-party software notices, the Apache 2.0 license and expanded
  artwork and font credits in Linux and Windows packages.
- Document the public s3raycast checkout, fix the bitmap and vector font
  catalogs and remove the private Visual Studio build instructions.
- Fix bitmap font directory conversion and document the positional arguments.
- Remove local paths from the sample logo metadata and MinGW assertions.

## v0.3.0

- Regenerate `builds/SHA256SUMS` after `make all` builds both archives.
- Reject non-finite Hershey scales and out-of-range pen advances
  before converting to integers in `draw()` and `draw_len()`.
- Allow JPEG input from read-only VFS files without a `write()`
  method. Close the file if a required stream method is missing.
- Speed up opaque Hershey text and shallow or steep lines by drawing
  consecutive pixels in horizontal or vertical runs.
- Read PNG samples directly from each scanline, skip redundant scaling
  of 8-bit channels and use unsigned shifts when reading PNG fields.
- Compile out unused PNG gamma correction. PNG colors are unchanged.
- Restrict drawing coordinates, dimensions and scroll offsets to signed
  32-bit values to match the ESP32-S3. Oversized inputs that previously
  clipped on 64-bit desktops now raise an exception.
- Use 32-bit arithmetic for visible lines and vector strokes. Keep
  wide calculations for clipping and a per-glyph coverage mask for
  translucent strokes.
- Use single precision for polygon rotation, quarter-turn detection and
  arcs. Recognized quarter turns still use exact integer transformations.
  Rounding can shift a vertex near a half-pixel boundary.
  Very large offsets from the pivot can lose more precision.

## v0.2.0

Use MicroPython v1.29.0 and s3raycast v0.2.0 for both desktop packages.

### Updating existing programs

- Desktop `time` and `utime` now use the ESP32-S3 epoch of 2000. `time()` returns integer seconds, `time_ns()` uses the same epoch, and `localtime()` and `gmtime()` return eight UTC fields. Add 946684800 to seconds for Unix timestamps. Replace desktop-only `clock()` with `ticks_us()` and `ticks_diff()`. Tick counters wrap at `2**30`.
- Pass the timestamps from `os.stat()` directly to `localtime()`. Remove any manual Unix-to-2000 adjustment for those fields. Both desktops use Gregorian dates. Keep dates between 1970 and 2099 for compatibility with the board.
- `sleep()`, `sleep_ms()` and `sleep_us()` recheck elapsed time on a monotonic clock to prevent short waits after early wakeups. Use `sleep_us()` for sub-millisecond delays.
- `machine.freq(hz)` now truncates to whole MHz and accepts 20, 40, 80, 160 or 240 MHz. Invalid rates raise `ValueError` without interrupting the simulated cycle counter.
- Windows builds replace `SDL2.dll` atomically to prevent crashes when rebuilding while an example is running under Wine.
- `show()` now returns `None`, matching the ESP32 driver. Use `show(0)` if you need an integer zero. For frame pacing, pass the target interval in milliseconds and sleep for the returned delay.
- Redraw the entire frame in each `pipeline(draw, count)` callback. Multi-frame batches alternate two framebuffer contents. SDL presents each frame synchronously.
- Remove surplus positional arguments from `clear()`, tuple-form `bitmap()` and `map_bitarray_to_rgb565()`. Use `fill(color, alpha)` for translucent fills.

### Desktop packages

- Both desktop builds read the game file list from `s3raycast/desktop/package.txt`. Use `desktop/play.py` for The Sunless Vault. Existing game launcher names are unchanged.
- Vault now prioritizes its desktop adapters and waits for held controls to be released after focus loss or controller replacement.
- Extract into a fresh folder. Local rebuilds move retired v0.1.0 adapters from `unix/` into a backup under `NOTES/`.
- Packages include the SIL Open Font License, font credits and Kenney artwork notices.

### Board configurations

- Pass `SPI_BUS`, `I80_BUS` or `RGB_BUS` to `ESPLCD`. The driver accepts board rotation tables and emulates DMA buffer selection and display color modes.
- The packaged desktop profile supplies `machine.Pin`, `machine.freq`, `machine.SPI`, `machine.I2C` and `m5cores3`. Peripheral reads return zeros, writes are discarded and I²C scans find no devices.

### Drawing and images

- RGB565 blending rounds each channel to the nearest value. Translucent Hershey strokes blend once per pixel per glyph, including across wrapped edges. Hershey strokes and `draw_len()` use ESP32-S3 single precision so fractional scales such as 0.7 place glyphs consistently.
- Polygon fills preserve single-pixel spans in either winding direction and skip collinear paths. Rotation uses the ESP32 angle precision and handles repeated quarter turns.
- Polygon fills include the top scan line and exclude the bottom one. Earlier builds skipped both on rectangles. Vertically wrapped fills skip polygons entirely outside the unwrapped horizontal axis.
- Overlapping RGB565 blits preserve the source pixels. JPEG and PNG drawing clips at display edges.
- Interlaced PNGs blend each sample once. Decoding accepts unused padding in the final IDAT chunk and rejects incomplete streams and bad checksums. PNG exports support up to 853 pixels per row.

### Native modules

- The original `draw_pixel` and `fast_hline` functions retain their 16-bit coordinate signatures. The prefixed `s3lcd_draw_pixel` and `s3lcd_fast_hline` accept wider coordinates. The `sdl_pin_p` protocol remains available.
- Recompile native modules against the updated `s3lcd.h` after updating references to `frame_buffer_size` and `rotations_len` to `frame_buffer_size_bytes` and `rotation_count`. The desktop driver no longer exposes `dma_buffer`, `dma_buffer_size`, panel gaps, mirror flags or the `COLOR565_R/G/B` masks.

## v0.1.0

See the [release notes, archives and checksums](https://github.com/russhughes/s3lcd_sdl2/releases/tag/v0.1.0).
