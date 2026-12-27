Asset utilities
===============

These conversion tools run with Python 3 on the development computer. Run
them from the source checkout. The packaged demos already include their
assets. Use ``-h`` on a converter for its input and output options.

.. list-table::
   :header-rows: 1
   :widths: 47 53

   * - Script under ``utils/``
     - Purpose
   * - ``font_from_romfont.py``
     - Convert ROM glyphs for ``Display.text()``.
   * - ``font2bitmap.py``
     - Use FreeType to build a font for ``Display.write()``.
   * - ``monofont2bitmap.py``
     - Convert a monospaced font with Pillow.
   * - ``png_from_font.py``
     - Render a font preview using PyPNG.
   * - ``imgtobitmap.py``
     - Convert a single image to a bitmap module with Pillow.
   * - ``sprites2bitmap.py``
     - Convert a sprite sheet into indexed frames with Pillow.

See :doc:`fonts` for font examples and :doc:`s3lcd` for drawing calls.
The separate ``utils/package_desktop.py`` helper runs automatically from
the Makefile. It assembles demo folders, game launchers, licenses and archives.
