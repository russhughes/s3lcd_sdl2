s3lcd API reference
===================

.. py:module:: s3lcd

The SDL2 driver draws into a writable RGB565 buffer. Coordinates start at
the top left. Positive x moves right and positive y moves down. Distances
are logical pixels even when the window is enlarged. Call ``show()`` to
present the frame.

Pass drawing arguments by position. The defaults below show which trailing
arguments you can omit. The constructor accepts keywords, and the JPEG
methods accept ``detailed_errors`` by keyword. Drawing methods return
``None`` unless a return value is listed.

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
   ``WRAP_V`` and ``WRAP`` wrap coordinates for pixel and line primitives.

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

   Select an orientation modulo four. Odd orientations exchange the original
   width and height. The window stays upright. Redraw and recreate any
   ``framebuf`` view with the new dimensions. Rotation resets vertical scrolling.

.. py:method:: Display.reset()

   Compatibility call with no effect on the desktop.

.. py:method:: Display.show(frame_time=0, path_name='')

   Upload the frame and return the remaining delay in milliseconds for
   the requested frame interval. The caller handles the delay, for example
   ``time.sleep_ms(lcd.show(33))``. Supply a filename prefix such as
   ``lcd.show(0, "frame")`` to save numbered BMP files starting at
   ``frame_0.bmp``. Until manual polling begins, ``show()`` processes events
   and raises ``SystemExit`` on SDL quit.

.. py:method:: Display.save(filename)

   Save the last presented texture as a BMP at the renderer output size.
   Call ``show()`` first. For logical pixels use ``png_write()``.

.. py:method:: Display.pipeline(draw, count)

   Call a zero-argument drawing function and present its result once per
   iteration. Supply a positive frame count. Leave ``show()`` out of the
   callback. Presentation is synchronous on SDL2.

Colors and shapes
-----------------

.. py:function:: color565(r, g, b)

   Convert three 8-bit channels to one RGB565 integer. The module provides
   ``BLACK``, ``WHITE``, ``RED``, ``GREEN``, ``BLUE``, ``CYAN``,
   ``MAGENTA`` and ``YELLOW``. Alpha ranges from 0 (unchanged) to
   255 (opaque). Use ``TRANSPARENT`` for a text background you want to keep.

.. py:method:: Display.clear(value=0)

   Repeat the low byte in both bytes of every pixel. For example,
   ``clear(0x42)`` produces ``0x4242``. Use ``fill()`` for a full color value.

.. py:method:: Display.fill(color=BLACK, alpha=255)
               Display.fill_rect(x, y, w, h, color=WHITE, alpha=255)
               Display.rect(x, y, w, h, color=WHITE, alpha=255)

   Fill the screen, fill a rectangle or draw its outline. Rectangle sizes
   are widths and heights measured from the upper-left corner.

.. py:method:: Display.pixel(x, y, color=WHITE, alpha=255)
               Display.line(x0, y0, x1, y1, color=WHITE, alpha=255)
               Display.hline(x, y, w, color=WHITE, alpha=255)
               Display.vline(x, y, h, color=WHITE, alpha=255)

   Draw a point, a line between endpoints or a horizontal or vertical
   segment of the specified length. ``pixel(x, y)`` writes white.
   Read a point with ``fb.pixel(x, y)`` on a shared framebuffer.

.. py:method:: Display.circle(x, y, r, color=WHITE, alpha=255)
               Display.fill_circle(x, y, r, color=WHITE, alpha=255)

   Draw a circle or disk centered at ``(x, y)`` with radius ``r``.

.. py:method:: Display.arc(x, y, start, end, segments, rx, ry, width, color)
               Display.fill_arc(x, y, start, end, segments, rx, ry, color)

   Draw an elliptical arc or filled sector. Angles are integer **degrees**
   measured clockwise from the right. Use positive radii, a positive segment
   count and a positive stroke width for the outline.

.. py:method:: Display.polygon_center(points)

   Return the integer centroid as ``(cx, cy)``. Use a list of coordinate
   pairs enclosing nonzero area.

.. py:method:: Display.polygon(points, x, y, color=WHITE, alpha=255, angle=0, cx=0, cy=0)
               Display.fill_polygon(points, x, y, color=WHITE, alpha=255, angle=0, cx=0, cy=0)

   Rotate the points in **radians** around the local pivot ``(cx, cy)``,
   then translate by ``(x, y)``. The outline joins consecutive points.
   Repeat the first point to close it. Fill handles up to 32 intersections
   per scan line.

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
   Use the same scale for measuring and drawing. See :doc:`fonts`.

Images and buffers
------------------

.. py:method:: Display.blit_buffer(buffer, x, y, width, height, alpha=255)

   Copy packed native-order RGB565 pixels, clipping to the display. Supply
   at least ``2 * width * height`` bytes for the complete source.

.. py:method:: Display.bitmap(image, x, y, alpha=255)
               Display.bitmap(module, x, y, index=0, alpha=255)

   For a tuple ``(buffer, width, height)``, the fourth argument is alpha.
   For an indexed bitmap module it selects a zero-based sprite. Pass alpha
   fifth in that case. Modules provide ``WIDTH``, ``HEIGHT``, ``BPP``,
   ``BITMAP`` and ``PALETTE``, with optional ``BITMAPS`` for sprite sheets.

.. py:function:: map_bitarray_to_rgb565(bits, output, width, color=WHITE, bg_color=BLACK)

.. py:method:: Display.map_bitarray_to_rgb565(bits, output, width, color=WHITE, bg_color=BLACK)

   Expand a one-bit image into a writable RGB565 buffer. Input rows are
   byte-aligned, most significant bit first. Supply two output bytes per pixel.

.. py:method:: Display.jpg(source, x, y, *, detailed_errors=True)
               Display.jpg_decode(source, *, detailed_errors=True)
               Display.jpg_decode(source, x, y, width, height, *, detailed_errors=True)

   Supply a filename string or encoded JPEG bytes. ``jpg()`` draws directly
   at the destination. ``jpg_decode()`` returns a tuple of RGB565 bytearray,
   width and height. Supply all four source crop arguments together.
   Set ``detailed_errors=False`` for shorter decoder errors.

   .. code-block:: python

      tile = lcd.jpg_decode("examples/jpg_tests/logo-64x64.jpg", 0, 0, 32, 32)
      lcd.bitmap(tile, 10, 12, 192)

.. py:method:: Display.png(source, x, y)
               Display.png_write(filename)
               Display.png_write(filename, x, y, width, height)

   Load a PNG filename or encoded bytes, including transparency.
   ``png_write()`` returns the encoded size for the full framebuffer or
   a rectangle inside it. The saved pixels exclude window scaling and
   presentation-only scrolling.

Scrolling
---------

.. py:method:: Display.scroll(xstep, ystep[, fill])
               Display.scroll_dma(xstep, ystep[, fill])
               Display.show_scroll_dma(xstep, ystep[, fill])

   Shift the framebuffer. Positive steps move right and down. Omit the fill
   argument to keep exposed pixels, or pass a color to replace them.
   Both DMA variants run synchronously. ``show_scroll_dma()`` presents
   the current frame before shifting it.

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

.. py:method:: Display.scancode_from_name()

   The current binding rejects a key-name argument. Use
   ``pin.bind_key("Space")`` and ``pin.info()[1]`` to obtain its scancode.
