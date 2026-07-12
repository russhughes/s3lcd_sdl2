====================
S3LCD Class Methods
====================



--------------------
 Class  s3lcd
--------------------


.. class::  s3lcd(width, height, reset, rotations, rotation, options)


    * **Required Parameters:**
        * ``width``: width of the display
        * ``height``: height of the display

    * **optional keyword parameters:**
        * ``x``: x coordinate of the display
        * ``y``: y coordinate of the display
        * ``x_scale``: x scale factor
        * ``y_scale``: y scale factor
        * ``title``: window title
        * ``window_flags``: SDL window flags
        * ``render_flags``: SDL render flags
        * ``options``: options

.. method:: init()

Initialize the display, This method must be called before any other methods.

.. method:: reset()

Reset the display.

.. method:: fill_rect(`x`, `y`, `w`, `h`, `color`. `alpha`)

Draw a filled rectangle.

    * **Required Parameters:**
        * ``x``: x position of the top left corner
        * ``y``: y position of the top left corner
        * ``w``: width
        * ``h``: height

    * **Optional Parameters:**
        * ``color``: color of the rectangle
        * ``alpha``: alpha value of the rectangle


.. method:: clear(`color_byte`)

Fast framebuffer clear to given color. The the high and low bytes of the color will be set to given byte.

    * **optional parameters:**
        * ``color_byte``: color to fill, defaults to 0x00 BLACK


.. method:: fill(`color`)

Fill the screen with the given color.


    * **Optional Parameters:**
        * ``color``: color to fill the display
        * ``alpha``: defaults to 255


.. method:: pixel(x, y, color, alpha)

Draw a pixel at the given coordinates.

    * **Required parameters:**
        * ``x``: x coordinate of the pixel
        * ``y``: y coordinate of the pixel

    * **Optional Parameters:**
        * ``color`` defaults to WHITE
        * ``alpha`` defaults to 255


.. method:: line(x0, y0, x1, y1, color, alpha)

Draw a line from (x0, y0) to (x1, y1).

    * **Required Parameters:**
        * ``x0``: x coordinate of the start of the line
        * ``y0``: y coordinate of the start of the line
        * ``x1``: x coordinate of the end of the line
        * ``y1``: y coordinate of the end of the line

    * **Optional Parameters:**
        * ``color``: defaults to WHITE
        * ``alpha``: defaults to 255


.. method:: blit_buffer(buffer, x, y, width, height,alpha)

Draw a buffer to the screen.

    * **Required Parameters:**

        * ``buffer``: a buffer object containing the image data
        * ``x``: x coordinate of the top left corner of the image
        * ``y``: y coordinate of the top left corner of the image
        * ``width``: width of the image
        * ``height``: height of the image

    * **Optional Parameters:**
        * ``alpha``: defaults to 255


.. method:: draw(font, string|int, x, y, {color , scale, alpha})

Draw a string or a single character.

    * **Required Parameters:**
        * ``font``: a font module
        * ``string``: a string or a single character
        * ``x``: x coordinate of the top left corner of the string
        * ``y``: y coordinate of the top left corner of the string

    * **Optional Parameters:**
        * ``color``: defaults to WHITE
        * ``scale``: defaults to 1
        * ``alpha``: defaults to 255


.. method:: draw_len(font, string|int, scale)

Returns the width of the string in pixels if drawn with the given font and scale (default 1).

    * **Required Parameters:**
        * ``font``: a font module
        * ``string``: a string or a single character

    * **Optional Parameters:**
        * ``scale``: scale of the string (default 1)


.. method:: write_len(font, string)

return the width in pixels of the string or character if written with a font.

    * **Required Parameters:**
        * ``font``: a font module
        * ``string``: a string or a single character

.write(font, s, x, y, fg, bg, alpha)
write a string or character to the display.

    * **Required Parameters:**
        * ``font``: a font module
        * ``s``: a string or a single character
        * ``x``: the x position of the string or character
        * ``y``: the y position of the string or character

    * **Optional Parameters:**
        * ``fg``: the foreground color of the string or character
        * ``bg``: the background color of the string or character
        * ``alpha``: the alpha value of the string or character


.. method:: bitmap(bitmap, x, y, alpha)


    * **Required Parameters:**
        * ``bitmap``: a tuple of (width, height, data)
        * ``x``: x position
        * ``y``: y position

    * **Optional Parameters:**
        * ``alpha``: alpha value (0-255)


.. method:: bitmap2(bitmap, x, y, alpha, index)

bitmap: a bitmap module created by imgtobitmap.py utility

    * **Required Parameters:**
        * ``x``: x position
        * ``y``: y position

    * **Optional Parameters:**
        * ``index``: index of the character in the map
        * ``alpha``: alpha value (0-255)


.. method:: text(font, x, y, text {, color, background, alpha})

Draw text on the screen using converted font module

    * **Required Parameters:**
        * ``font``: a font module created by font2bitmap.py utility
        * ``x``: x position
        * ``y``: y position
        * ``text``: text to display

    * **Optional Parameters:**
        * ``color``: text color
        * ``background``: background color
        * ``alpha``: alpha value (0-255)


.. method:: rotation(rotation)

Set the display rotation.

    * **Required Parameters:**
        * ``rotation``: 0=Portrait, 1=Landscape, 2=Reverse Portrait (180), 3=Reverse Landscape (180)


.. method:: width()

Returns the width of the display in pixels.


.. method:: height()

Returns the height of the display in pixels.


.. method:: scroll(xstep, ystep{, fill=0})

Scroll the framebuffer in the given direction.

    * **Required Parameters:**
        * ``xstep``: Number of pixels to scroll in the x direction. Negative values scroll left, positive values scroll right.
        * ``ystep``: Number of pixels to scroll in the y direction. Negative values scroll up, positive values scroll down.

    * **Optional Parameters:**
        * ``fill``: Fill color for the new pixels.

Based on the MicroPython framedbuffer scroll function.

.. method:: hline(x, y, w {, color, alpha})

Draw a horizontal line.

    * **Required Parameters:**
        * ``x``: x coordinate
        * ``y``: y coordinate
        * ``w``: width

    * **Optional Parameters:**
        * ``color``: color
        * ``alpha``: alpha

.. method:: vline(x, y, w {, color, alpha})

Draw a vertical line.

    * **Required Parameters:**
        * ``x``: x coordinate
        * ``y``: y coordinate
        * ``w``: width

    * **Optional Parameters:**
        * ``color``: color
        * ``alpha``: alpha

.. method:: circle(xm, ym, r {,color, alpha}])

Draw a circle.

    * **Required Parameters:**
        * ``xm``: x coordinate
        * ``ym``: y coordinate
        * ``r``: radius

    * **Optional Parameters:**
        * ``color``: color
        * ``alpha``: alpha

.. method:: fill_circle(xm, ym, r {,color, alpha})

Draw a filled circle.

    * **Required Parameters:**
        * ``xm``: x coordinate
        * ``ym``: y coordinate
        * ``r``: radius

    * **Optional Parameters:**
        * ``color``: color
        * ``alpha``: alpha

.. method:: rect(x, y, w, h {, color, alpha})

Draw a rectangle.

    * **Required Parameters:**
        * ``x``: x coordinate
        * ``y``: y coordinate
        * ``w``: width
        * ``h``: height

    * **Optional Parameters:**
        * ``color``: color
        * ``alpha``: alpha

.. method:: color565(r, g, b)

Convert RGB888 to RGB565.

    * **Required Parameters:**
        * ``r``: red
        * ``g``: green
        * ``b``: blue

.. method:: map_bitarray_to_rgb565(bitarray, buffer, width {, color, bg_color})

Map a bitarray to a buffer of RGB565 pixels.

    * **Required Parameters:**
        * ``bitarray``: bitarray
        * ``buffer``: buffer
        * ``width``: width

    * **Optional Parameters:**
        * ``color``: color
        * ``bg_color``: background color

.. method:: jpg(filename, x, y)

Draw jpg from a file at x, y

    * **Required Parameters:**
        * ``filename``: filename
        * ``x``: x
        * ``y``: y

.. method:: jpg_decode(filename {, x, y, width, height})

Decode a jpg file and return it or a portion of it as a tuple containing a blittable buffer,
the width and height of the buffer.

    * **Required Parameters:**
        * ``filename``: filename

    * **Optional Parameters:**
        * ``x``: x
        * ``y``: y
        * ``width``: width
        * ``height``: height

.. method:: png(filename, x, y)

Draw a PNG image on the display

    * **Required Parameters:**
        * ``filename``: the name of the file to load
        * ``x``: the x coordinate to draw the image
        * ``y``: the y coordinate to draw the image

.. method:: png_write(file_name{ x, y, width, height})

save the framebuffer to a png file using PNGenc from
https://github.com/bitbank2/PNGenc

    * **Required Parameters:**
        * ``filename``: the name of the file to save

    * **Optional Parameters:**
        * ``x``: the x coordinate to start saving
        * ``y``: the y coordinate to start saving
        * ``width``: the width of the area to save
        * ``height``: the height of the area to save

    * **Returns:**
        * ``file``: size in bytes of the saved file

.. method:: polygon_center(polygon)

Return the center of a polygon as an (x, y) tuple

    * **Required Parameters:**
        * ``polygon``: a list of (x, y) tuples

.. method:: polygon(polygon, x, y {, color, alpha, angle, cx, cy})

Draw a polygon.

    * **Required Parameters:**
        * ``polygon``: a list of points [(x1, y1), (x2, y2), ...]
        * ``x``: x coordinate
        * ``y``: y coordinate

    * **Optional Parameters:**
        * ``color``: color
        * ``alpha``: alpha
        * ``angle``: angle to rotate the polygon
        * ``cx``: x coordinate of the center of rotation
        * ``cy``: y coordinate of the center of rotation

.. method:: fill_polygon(polygon, x, y {, color, alpha, angle, cx, cy})

Draw a filled polygon.

    * **Required Parameters:**
        * ``polygon``: a list of points [(x1, y1), (x2, y2), ...]
        * ``x``: x coordinate
        * ``y``: y coordinate

    * **Optional Parameters:**
        * ``color``: color
        * ``alpha``: alpha
        * ``angle``: angle to rotate the polygon
        * ``cx``: x coordinate of the center of rotation
        * ``cy``: y coordinate of the center of rotation

.. method:: draw_arc(`x`, `y`, `start_angle`, `end_angle`, `segments`, `rx`, `ry`, `w`, `color`)

Draw an arc.

    * **Required Parameters:**
        * ``x``: column to start at
        * ``y``: row to start at
        * ``start_angle``: start angle of the arc in degrees
        * ``end_angle``: end angle of the arc in degrees
        * ``segments``: number of segments to draw
        * ``rx``: x radius of the arc
        * ``ry``: y radius of the arc
        * ``w``: width of the arc
        * ``color``: color of the arc

.. method:: fill_arc(`x`, `y`, `start_angle`, `end_angle`, `segments`, `rx`, `ry`, `color`)

Draw a filled arc.

    * **Required Parameters:**
        * ``x``: column to start at
        * ``y``: row to start at
        * ``start_angle``: start angle of the arc in degrees
        * ``end_angle``: end angle of the arc in degrees
        * ``segments``: number of segments to draw
        * ``rx``: x radius of the arc
        * ``ry``: y radius of the arc
        * ``color``: color of the arc

.. method:: show()

Show the buffer on the SDL2 window.

    * **Optional Parameters:**
        * ``frame_time``: minimum time between frames in ms.
        * ``pathname``: path to save the frame as a .bmp file.

    * **Returns:**
        * ``delay_ms``: the time in ms to wait before the next frame or zero if no frame_time is set.

    * **Raises:**
        * ``ValueError``: if the buffer is the wrong size.
        * ``RuntimeError``: for any SDL2 errors.

.. method:: event()

Checks for events and returns a tuple describing the event if there is one,
otherwise returns None.

    * **Returns:**

        * ``None`` or a ``tuple`` describing the event

    * **Event Types:**

      - SDL_KEYDOWN or SDL_KEYUP

       +---------------+------------+----------------------------------------+
       | Index         | Item       | Description                            |
       +===============+============+========================================+
       | sdl.EVENT     | event_type | SDL_KEYDOWN or SDL_KEYUP               |
       +---------------+------------+----------------------------------------+
       | sdl.KEYNAME   | keyname    | name of the key pressed or released    |
       +---------------+------------+----------------------------------------+
       | sdl.MOD       | mod        | status of modifier keys (shift, ctrl,  |
       |               |            | alt, etc.)                             |
       +---------------+------------+----------------------------------------+

      - SDL_MOUSEMOTION

       Tuple: (event_type, x, y, xrel, yrel, state)

       +---------------+------------+------------------------------------+
       | Index         | Item       | Description                        |
       +===============+============+====================================+
       | sdl.EVENT     | event_type | SDL_MOUSEMOTION                    |
       +---------------+------------+------------------------------------+
       | sdl.X         | x          | coordinates of the mouse           |
       +---------------+------------+------------------------------------+
       | sdl.Y         | y          | coordinates of the mouse           |
       +---------------+------------+------------------------------------+
       | sdl.XREL      | xrel       | relative motion in the X direction |
       +---------------+------------+------------------------------------+
       | sdl.YREL      | yrel       | relative motion in the Y direction |
       +---------------+------------+------------------------------------+
       | sdl.STATE     | state      | state of the mouse buttons         |
       +---------------+------------+------------------------------------+

      - SDL_MOUSEBUTTONDOWN or SDL_MOUSEBUTTONUP

       Tuple: (event_type, x, y, button)

       +---------------+------------+------------------------------------------+
       | Index         | Item       | Description                              |
       +===============+============+==========================================+
       | sdl.EVENT     | event_type | SDL_MOUSEBUTTONDOWN or SDL_MOUSEBUTTONUP |
       +---------------+------------+------------------------------------------+
       | sdl.X         | x          | coordinates of the mouse                 |
       +---------------+------------+------------------------------------------+
       | sdl.Y         | y          | coordinates of the mouse                 |
       +---------------+------------+------------------------------------------+
       | sdl.BUTTON    | button     | button pressed or released               |
       +---------------+------------+------------------------------------------+

      - SDL_MOUSEWHEEL

       Tuple: (event_type, x, y, direction)

       +---------------+------------+------------------------------------+
       | Index         | Item       | Description                        |
       +===============+============+====================================+
       | sdl.EVENT     | event_type | SDL_MOUSEWHEEL                     |
       +---------------+------------+------------------------------------+
       | sdl.X         | x          | amount scrolled horizontally       |
       +---------------+------------+------------------------------------+
       | sdl.Y         | y          | amount scrolled vertically         |
       +---------------+------------+------------------------------------+
       | sdl.DIRECTION | direction  | direction of the scroll            |
       +---------------+------------+------------------------------------+

      - SDL_QUIT -- window close event raises SystemExit

      - ALL others events return a tuple containing the integer (event_type) id of the event

       Tuple: (event_type)

       +---------------+------------+-----------------------+
       | Index         | Item       | Description           |
       +===============+============+=======================+
       | sdl.EVENT     | event_type | integer event_type id |
       +---------------+------------+-----------------------+


.. method:: save()

Save the famebuf to a BMP file.

Parameters
- filename: string

Example

.. method:: vscrdef(tfa, height, bfa) : UNSUPPORTED -- NOP KEPT FOR COMPATIBILITY

Set the vertical scrolling parameters.

Parameters
- tfa is the top fixed area in pixels. The top fixed area is the upper portion of the display frame buffer that will not be scrolled.
- height is the total height in pixels of the area scrolled.
- bfa is the bottom fixed area in pixels. The bottom fixed area is the lower portion of the display frame buffer that will not be scrolled.


.. method:: vscsad(vssa) : UNSUPPORTED -- NOP KEPT FOR COMPATIBILITY

Set the vertical scroll address.

Parameters
  vssa is the vertical scroll start address in pixels. The vertical scroll start address is
  the line in the frame buffer that will be the first line shown after the TFA.

Example


.. method:: deinit()

Deinitialize the s3lcd object and frees allocated memory.

--------------------
 Class  Pin
--------------------


.. class::  Pin(id, mode=Pin.IN, pull=-1, value=None, drive=0, alt=-1)

Configure Virtual I/O pins.

    * **Required Parameters:**
        * ``id``: (int) pin id number

    * **Optional Parameters:**
        * ``mode``: specifies the pin mode, Currently only Pin.IN is supported.
        * ``pull``: specifies if the pin has a pull resistor attached.
            - ``None`` -
            - ``Pin.PULL_UP`` -  Pull up resistor enabled.
            - ``Pin.PULL_DOWN`` - Pull down resistor enabled.
        * ``value``: unsupported
        * ``drive``: unsupported
        * ``alt``: unsupported

.. method:: Pin.value(value)

Sets or returns the current value of the virual pin.

    * **Optional Parameters:**
        * ``value``: Unsupported. Currently only input pins are supported.


.. method:: Pin.init(id, mode=Pin.IN, pull=-1, value=None, drive=0, alt=-1)

Re-initializes the I/O pin with the given parameters.

    * **Required Parameters:**
        * ``id``: (int) pin id number

    * **Optional Parameters:**
        * ``mode``: specifies the pin mode, Currently only Pin.IN is supported.
        * ``pull``: specifies if the pin has a pull resistor attached.
            - ``None`` -
            - ``Pin.PULL_UP`` -  Pull up resistor enabled.
            - ``Pin.PULL_DOWN`` - Pull down resistor enabled.
        * ``value``: unsupported
        * ``drive``: unsupported
        * ``alt``: unsupported

    * **Returns:**
        * ``None``


.. method:: Pin.deinit(id)

Disables the specified virual pin.

    * **Required Parameters:**
        * ``id``: Virutal pPin to disable.


.. method:: Pin.bind_key(id)

Binds the virtual pin to a keyobard button using it's SDL2 Keyname or Scancode.

    * **Required Parameters:**
        * ``id``: Virutal pPin to disable.
        * ``key`` : SDL2 Keyname or Scancode.


.. method:: Pin.bind_mouse(id)

Binds the virtual pin to a mouse button.

    * **Required Parameters:**
        * ``id``: Virutal pPin to disable.
        * ``button`` : Mouse button number.


.. method:: Pin.pull(pull)

Get or set the virtual I/O pin's pull state.

    * **Optional Parameters:**
        * ``pull``: New pull state
            - ``None``
            - ``Pin.PULL_UP``
            - ``Pin.PULL_DOWN``

    * **Retruns**
        * The current pins pull setting if no parameter given.
