s3lcd API reference
===================

.. py:module:: s3lcd

The SDL2 driver draws into a writable RGB565 buffer. Coordinates start at
the top left. Positive x moves right and positive y moves down. Distances
are logical pixels even when the window is enlarged. Call ``show()`` to
present the frame.

This reference covers v0.4.0. Rebuild native extensions with the new
``s3lcd.h``. Replace ``frame_buffer_size`` with ``frame_buffer_size_bytes``
and ``rotations_len`` with ``rotation_count``. Desktop DMA emulation uses
``dma_rows`` and ``dma_buffer_count`` without a hardware DMA buffer.
The panel gap and mirror fields and ``COLOR565_R``, ``COLOR565_G`` and
``COLOR565_B`` masks have been removed.

Pass drawing arguments by position. The defaults below show which trailing
arguments you can omit. The constructor accepts keywords, and the JPEG
methods accept ``detailed_errors`` by keyword. Drawing methods return
``None`` unless a return value is listed.

Board configurations
--------------------

.. py:class:: SPI_BUS(*args, **kwargs)
              I80_BUS(*args, **kwargs)
              RGB_BUS(*args, **kwargs)

   Each constructor returns a bus object for use with ``ESPLCD``.
   The desktop accepts arbitrary bus arguments without validating wiring,
   clock speeds, synchronization signals or DMA settings.

.. py:class:: ESPLCD(bus, width, height, *, rotation=0, rotations=None, options=0, **kwargs)

   Pass the bus first or use ``bus=``. Desktop keywords such as ``scale``
   and ``title`` also work with a bus. The initial rotation sets the logical
   dimensions before ``init()``.

   .. code-block:: python

      import s3lcd

      bus = s3lcd.I80_BUS((39, 40, 41, 42, 45, 46, 47, 48), dc=7, wr=8)
      lcd = s3lcd.ESPLCD(bus, 170, 320, rotation=1, reset=5, scale=2)
      assert (lcd.width(), lcd.height()) == (320, 170)

   A custom ``rotations`` table supplies 1 to 255 seven-field entries.
   Each entry starts with the logical width and height and must preserve
   the pixel count. The constructor indexes the full table, so the ESP32-S3
   Box can select its fifth entry with ``rotation=4``. Later calls to
   ``rotation(n)`` use ``n`` modulo four. Short tables repeat. SDL ignores
   panel gaps, axis flags and mirroring.

   The constructor accepts and ignores ``reset``, ``custom_init``,
   ``color_space``, ``inversion_mode`` and ``idle_mode``. Call the display
   mode methods explicitly to preview color effects. The bus type,
   ``software_rotation`` and ``dual_cs`` determine which DMA methods are
   available. Displays without a bus use SPI-style defaults.

   The packaged desktop interpreters provide ``machine.Pin`` and
   ``machine.freq()``. The simulated clock defaults to 240 MHz.
   ``machine.freq(hz)`` discards fractional MHz and accepts 20, 40, 80,
   160 or 240 MHz. Other rates raise ``ValueError`` and leave the previous
   setting in effect. Changing the rate affects ``time.ticks_cpu()`` and
   leaves the host CPU clock unchanged.

   Board setup code can also import ``machine.SPI``, ``machine.I2C`` and
   ``m5cores3``. The desktop accepts connection settings, discards writes
   and returns zero-filled data for reads, including ``I2C.readfrom_mem()``.
   An I²C scan returns an empty list. The CoreS3 module provides
   ``M5CoreS3`` and a default ``M5`` instance with an ``i2c_sys_bus``
   attribute. No host hardware is accessed.

Windows and buffers
-------------------

.. py:class:: Display(width, height, scale=1, *, x, y, x_scale, y_scale, title, window_flags, render_flags, options=0)

   ``ESPLCD`` is an alias for ``Display``. Supply positive dimensions.
   Integer scales range from 1 to 16. Each scaled dimension may be at most
   8192 pixels. Both axes use ``scale`` unless overridden individually.

   By default SDL centers the window, shows it, chooses the renderer and
   uses the script name as the title. Set ``x`` and ``y`` to position it.
   Examples of optional flags include ``SDL_WINDOW_BORDERLESS`` and
   ``SDL_RENDERER_PRESENTVSYNC``. The ``options`` flags ``WRAP_H``,
   ``WRAP_V`` and ``WRAP`` wrap coordinates horizontally, vertically or
   on both axes for pixels, lines, polygons and Hershey vector text.

   Drawing coordinates, dimensions and scroll offsets must fit a signed
   32-bit integer, from -2,147,483,648 to 2,147,483,647. Values outside
   this range are rejected before clipping. Individual methods may set
   narrower limits. For code that also runs on ESP32-S3 MicroPython
   v1.29.0, use -2,147,483,647 as the minimum. Its integer conversion
   rejects -2,147,483,648.

   Construction allocates two bytes per pixel in native byte order.
   Use a shared ``framebuf`` view for additional operations or pixel reads.

   .. code-block:: python

      import s3lcd, framebuf

      lcd = s3lcd.Display(320, 170, 2, title="Shared pixels")
      fb = framebuf.FrameBuffer(lcd, 320, 170, framebuf.RGB565)
      lcd.fill(s3lcd.BLUE)
      fb.text("Ready", 8, 8, s3lcd.WHITE)
      assert fb.pixel(0, 0) == s3lcd.BLUE

.. py:method:: Display.init()

   Open the window and renderer. Calling this twice without closing raises
   ``ValueError``. Initialize before presenting or polling.

.. py:method:: Display.deinit()

   Close the controller and SDL resources. Existing framebuffer views remain
   valid. You can call ``init()`` again. Use ``finally`` for cleanup.

.. py:method:: Display.title(text)

   Change the open window's title.

.. py:method:: Display.width()
               Display.height()

   Return the current logical width or height.

.. py:method:: Display.rotation(n)

   Select an orientation modulo four. By default odd orientations exchange the original
   width and height. The window stays upright. Redraw and recreate any
   ``framebuf`` view with the new dimensions. Rotation resets vertical scrolling.

.. py:method:: Display.reset()

   This call has no effect on desktop SPI, I80 and busless displays.
   An explicit ``RGB_BUS`` has no command channel, so ``reset()``,
   ``idle_mode()``, ``vscrdef()`` and ``vscsad()`` raise
   ``NotImplementedError`` on that bus.

.. py:method:: Display.inversion_mode(value)
               Display.idle_mode(value)

   Pass ``True`` to enable a mode or ``False`` to disable it. Inversion
   complements the RGB565 colors. Idle mode uses the high bit of each
   channel to display eight colors. Both can be active together.

   The next ``show()`` applies the modes to the window and BMP captures.
   The framebuffer and ``png_write()`` retain the original colors.
   Inversion stays enabled across window restarts until disabled.
   Set idle mode after ``init()``, which resets it to off.

.. py:method:: Display.dma_buffers([count])

   After ``init()``, query the emulated SPI or I80 staging buffer count
   or pass ``1`` or ``2`` to set it. Both forms return the active count.
   It starts at two when either dimension exceeds ``dma_rows`` and one
   otherwise. Set ``dma_rows`` in the constructor (1 to 65535, default 16).
   RGB buses raise ``NotImplementedError``. Changing the count does not
   allocate DMA memory or affect presentation speed.

   An invalid count raises ``ValueError``. Calling ``dma_buffers()`` without
   an open display raises ``OSError(ENODEV)``. During ``pipeline()``, you
   can query the count. Changing it or either color mode raises
   ``OSError(EBUSY)``.

.. py:method:: Display.show([frame_time[, path_name]])

   ``lcd.show()`` presents the frame and returns ``None``, matching the
   hardware driver. In v0.1.0 it returned zero. Passing a frame interval
   in milliseconds returns the remaining delay for the caller to sleep. For example, use
   ``time.sleep_ms(lcd.show(33))`` for a 33 ms interval. Use ``lcd.show(0)``
   to present immediately and return ``0``. Supply a filename prefix such as
   ``lcd.show(0, "frame")`` to save numbered BMP files starting at
   ``frame_0.bmp``. Until manual polling begins, ``show()`` processes events
   and raises ``SystemExit`` on SDL quit.

.. py:method:: Display.save(filename)

   Save the last presented texture as a BMP at the renderer output size.
   Call ``show()`` first. For logical pixels use ``png_write()``.

.. py:method:: Display.pipeline(draw, count)

   Call a zero-argument drawing function and present its result once per
   iteration. Call ``init()`` first and supply a positive frame count.
   Presentation is synchronous on SDL2. RGB buses, software rotation
   and dual chip selects raise ``ValueError``.

   Redraw the whole frame on every call. For multi-frame batches SDL
   allocates a second RGB565 buffer (two bytes per pixel) and alternates
   the contents between callbacks. The first callback sees the current
   framebuffer, the second starts with black, and subsequent callbacks
   see the frame from two calls earlier. Existing framebuffer views stay
   valid. Use ``show()`` instead for incremental updates.

   The callback may draw and use ``scroll()``. Calling ``show()``,
   ``rotation()``, ``png()``, ``scroll_dma()``, ``show_scroll_dma()``,
   ``vscrdef()``, ``vscsad()``, ``reset()``, ``deinit()`` or another
   ``pipeline()`` on the same display raises ``OSError(EBUSY)``.

Colors and shapes
-----------------

.. py:function:: color565(r, g, b)

   Convert three 8-bit channels to one RGB565 integer. The module provides
   ``BLACK``, ``WHITE``, ``RED``, ``GREEN``, ``BLUE``, ``CYAN``,
   ``MAGENTA`` and ``YELLOW``. Alpha ranges from 0 (unchanged) to
   255 (opaque). Use ``TRANSPARENT`` for a text background you want to keep.
   Blending rounds each RGB565 channel to the nearest representable value.

.. py:method:: Display.clear(value=0)

   Repeat the low byte in both bytes of every pixel. For example,
   ``clear(0x42)`` produces ``0x4242``. Use ``fill()`` for a full color value.
   An additional alpha argument raises ``TypeError``.

.. py:method:: Display.fill(color=BLACK, alpha=255)
               Display.fill_rect(x, y, w, h, color=WHITE, alpha=255)
               Display.rect(x, y, w, h, color=WHITE, alpha=255)

   Fill the screen, fill a rectangle or draw its outline. Rectangle sizes
   are widths and heights measured from the upper-left corner. ``fill_rect()``
   clips to the display and ignores nonpositive dimensions.

.. py:method:: Display.pixel(x, y, color=WHITE, alpha=255)
               Display.line(x0, y0, x1, y1, color=WHITE, alpha=255)
               Display.hline(x, y, w, color=WHITE, alpha=255)
               Display.vline(x, y, h, color=WHITE, alpha=255)

   Draw a point, a line between endpoints or a horizontal or vertical
   segment of the specified length. ``pixel(x, y)`` writes white.
   ``line()`` includes both endpoints. For fully visible shallow or steep
   lines, the renderer groups consecutive pixels into horizontal or
   vertical runs. Read a point with ``fb.pixel(x, y)`` on a shared framebuffer.

.. py:method:: Display.circle(x, y, r, color=WHITE, alpha=255)
               Display.fill_circle(x, y, r, color=WHITE, alpha=255)

   Draw a circle or disk centered at ``(x, y)`` with radius ``r``.

.. py:method:: Display.arc(x, y, start, end, segments, rx, ry, width, color)
               Display.fill_arc(x, y, start, end, segments, rx, ry, color)

   Draw an elliptical arc or filled sector. Angles are integer **degrees**
   measured clockwise from the right. Use positive radii, a positive segment
   count and a positive stroke width for the outline. The stroke extends
   inward from the specified radii. A width larger than the smaller
   radius fills the sector. Sweeps of 360 degrees or more draw one turn.
   The arc uses single-precision trigonometry. A vertex near a half-pixel
   boundary can round differently from earlier desktop releases.

.. py:method:: Display.polygon_center(points)

   Return the integer centroid as ``(cx, cy)``. Use a list of coordinate
   pairs enclosing nonzero area. A zero signed area raises ``ValueError``.

.. py:method:: Display.polygon(points, x, y, color=WHITE, alpha=255, angle=0, cx=0, cy=0)
               Display.fill_polygon(points, x, y, color=WHITE, alpha=255, angle=0, cx=0, cy=0)

   Rotate the points in **radians** around the local pivot ``(cx, cy)``,
   then translate by ``(x, y)``. The outline joins consecutive points.
   Repeat the first point to close it. Vertices must fit signed 32-bit
   coordinates before and after rotation. Angles use ESP32 single precision.
   The driver recognizes quarter turns in single precision, including
   repeated revolutions, and rotates those vertices using integer math.
   Other rotations use single-precision sine, cosine and coordinate
   arithmetic before rounding to the nearest pixel. Near a
   half-pixel boundary, a vertex can differ by one pixel across versions
   or platforms. Keep vertices near the pivot and use the translation
   arguments for placement. Large offsets can lose several pixels of
   precision or cause nearby vertices to coincide.

   Fill skips paths without three non-collinear points, including paths
   that become collinear after rounding. It handles up to 32 intersections
   per scan line and includes single-pixel spans in either winding direction.

   .. code-block:: python

      points = [(0, 0), (30, 0), (15, 24)]
      lcd.fill_polygon(points, 12, 8, s3lcd.GREEN, 180)
      lcd.polygon(points + [points[0]], 12, 8)

Text
----

.. py:method:: Display.text(font, text, x, y, fg=WHITE, bg=BLACK, alpha=255)

   Draw fixed-size bitmap glyphs using a character code, string or bytes.
   The text precedes the coordinates. For example, after ``import vga1_8x8``,
   use ``lcd.text(vga1_8x8, "HP", 4, 4, s3lcd.RED, s3lcd.TRANSPARENT)``.

.. py:method:: Display.write(font, text, x, y, fg=WHITE, bg=BLACK, alpha=255)
               Display.write_len(font, text)

   Draw a converted variable-width font such as ``NotoSans_32`` and return
   the advance in pixels, including clipped portions. ``write_len()``
   measures the text without drawing it.

.. py:method:: Display.draw(font, text, x, y, color=WHITE, scale=1.0, alpha=255)
               Display.draw_len(font, text, scale=1.0)

   Draw Hershey vector strokes, or measure their horizontal advance.
   Opaque glyphs use the line renderer without a coverage mask.
   Translucent strokes blend each pixel once per glyph, including at joins
   and crossings. The mask uses one bit per pixel in the glyph's bounding
   rectangle, even across wrapped edges. Masks larger than 128 bytes
   use temporary heap space.
   Use the same scale for measuring and drawing.
   Scale must be finite and between -8,421,504 and 8,421,504 inclusive.
   Non-finite scales raise ``ValueError``. Larger magnitudes and scaled pen
   advances outside the signed 32-bit range raise ``OverflowError``. See :doc:`fonts`.

Images and buffers
------------------

.. py:method:: Display.blit_buffer(buffer, x, y, width, height, alpha=255)

   Copy packed native-order RGB565 pixels, clipping to the display. Supply
   at least ``2 * width * height`` bytes for the complete source.
   Overlapping framebuffer views are supported. When source and display
   widths differ, the visible source region may need a temporary copy.

.. py:method:: Display.bitmap(image, x, y, alpha=255)
               Display.bitmap(module, x, y, index=0, alpha=255)

   For a tuple ``(buffer, width, height)``, the fourth argument is alpha.
   A fifth argument raises ``TypeError``.
   For an indexed bitmap module it selects a zero-based sprite. Pass alpha
   fifth in that case. Modules provide ``WIDTH``, ``HEIGHT``, ``BPP``,
   ``BITMAP`` and ``PALETTE``, with optional ``BITMAPS`` for sprite sheets.

.. py:function:: map_bitarray_to_rgb565(bits, output, width, color=WHITE, bg_color=BLACK)

.. py:method:: Display.map_bitarray_to_rgb565(bits, output, width, color=WHITE, bg_color=BLACK)

   Expand a one-bit image into a writable RGB565 buffer. Input rows are
   byte-aligned, most significant bit first. Supply two output bytes per pixel.
   The module function also accepts a display as its first argument for
   compatibility with ``s3lcd.map_bitarray_to_rgb565(lcd, bits, output, width)``.
   Supplying an extra argument after the background color raises ``TypeError``.

.. py:method:: Display.jpg(source, x, y, *, detailed_errors=True)
               Display.jpg_decode(source, *, detailed_errors=True)
               Display.jpg_decode(source, x, y, width, height, *, detailed_errors=True)

   Read-only VFS files work with ``readinto()``, ``seek()`` and ``close()``.
   Supply a filename string or encoded JPEG bytes. ``jpg()`` draws directly
   at the destination, clipping to the display. ``jpg_decode()`` returns
   an RGB565 bytearray, width and height as a tuple. Supply all four source crop arguments together.
   Use nonnegative source coordinates and positive dimensions. The result
   keeps the requested size and fills pixels beyond the source with black.
   Set ``detailed_errors=False`` for shorter decoder errors.

   .. code-block:: python

      tile = lcd.jpg_decode("examples/jpg_tests/logo-64x64.jpg", 0, 0, 32, 32)
      lcd.bitmap(tile, 10, 12, 192)

.. py:method:: Display.png(source, x, y)
               Display.png_write(filename)
               Display.png_write(filename, x, y, width, height)

   Load a PNG filename or encoded bytes. Drawing clips at the display edges
   and blends each sample once, including in interlaced Adam7 images.
   The decoder ignores PNG gamma metadata. It uses 8-bit channel
   values directly and rounds other sample depths to 8 bits before
   converting to RGB565.
   The decoder accepts padding after the compressed stream in the final
   IDAT chunk and checks the entire chunk's CRC. Incomplete streams and
   checksum failures raise ``RuntimeError``. A failed decode may have
   already drawn some pixels.
   ``png_write()`` returns the encoded size for the full framebuffer or
   a rectangle inside it. Empty or out-of-bounds rectangles return zero.
   The encoder accepts up to 853 pixels per row. For a wider display, save
   narrower rectangles. A wider export raises ``ValueError`` before the file
   is opened. An I/O error can leave a partial file. The saved pixels
   exclude window scaling and presentation-only scrolling.

Scrolling
---------

.. py:method:: Display.scroll(xstep, ystep[, fill])
               Display.scroll_dma(xstep, ystep[, fill])
               Display.show_scroll_dma(xstep, ystep[, fill])

   Shift the framebuffer. Positive steps move right and down. Omit the fill
   argument to keep exposed pixels, or pass a color to replace them.
   Both DMA variants run synchronously. ``show_scroll_dma()`` presents
   the current frame before shifting it. Invalid scroll arguments leave
   the previously presented frame unchanged.

.. py:method:: Display.vscrdef(top, rows, bottom)
               Display.vscsad(first_row)

   Keep top and bottom bands fixed. Their heights plus the positive scrolling
   row count must equal ``height()``. Set the absolute framebuffer row to
   show first below the top band. The region wraps during ``show()`` without
   modifying the buffer. For a 170-pixel display, ``lcd.vscrdef(10, 150, 10)``
   and ``lcd.vscsad(12)`` shift the middle by two rows.

Input
-----

.. py:method:: Display.controls()
               Display.poll()
               Display.poll_event()
               Display.get_mouse()

   See :doc:`input` for event formats, Xbox buttons and virtual pins.

.. py:method:: Display.scancode_from_name(name)

   Return the SDL scancode for a key name such as ``"Space"``, or zero
   if SDL does not recognize the name.
