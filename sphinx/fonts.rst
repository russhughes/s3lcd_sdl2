Fonts
=====

Choose ``text()`` for fixed-size VGA bitmaps, ``write()`` for converted
TrueType fonts or ``draw()`` for scalable Hershey strokes. The desktop
packages include all 35 modules listed in :doc:`modules`. The gallery
also shows converted variants that are not frozen into these packages.

.. code-block:: python

   import romans, NotoSans_32, vga1_8x8

   lcd.text(vga1_8x8, "HP", 8, 8)
   lcd.write(NotoSans_32, "Vault", 8, 32)
   lcd.draw(romans, "ABC", 8, 110, 0xffff, 1.5)
   lcd.show()

.. list-table:: Comparison of Bitmap and TrueType Fonts Attributes
   :widths: 10 30 30
   :header-rows: 1

   * - Attribute
     - Bitmap Fonts
     - TrueType Fonts
   * - Source
     - PC BIOS images
     - True-Type fonts
   * - Conversion Tool
     - font_from_romfont.py
     - font2bitmap.py
   * - Character Sets
     - 96 or 256 characters
     - User defined
   * - Pixel Sizes
     - 8x8, 8x16, 16x16, and 16x32
     - width up to 255 pixels
   * - Rendering Method
     - text() method
     - write() method


Bitmap Fonts
------------

The ``vga1`` modules contain 96 glyphs (codes 32–127). The ``vga2`` modules
contain 256 glyphs (codes 0–255). Use ``text()`` to draw them.

These adaptations of `VileR’s Ultimate Oldschool PC Font Pack <https://int10h.org/oldschool-pc-fonts/>`_
are distributed under `CC BY-SA 4.0 <https://creativecommons.org/licenses/by-sa/4.0/>`_.
See :doc:`building` for the font credits.

Bitmap Font Conversion
^^^^^^^^^^^^^^^^^^^^^^

The converter accepts a binary file or a directory of files. Include
the glyph dimensions in each filename, for example ``vga_8x8.bin``.
The first and last character codes are inclusive.

.. code-block:: sh

   python3 utils/font_from_romfont.py fonts/bitmap/vga_8x8.bin myfont.py -f 32 -l 127

.. literalinclude:: romfont.py
   :linenos:
   :language: python
   :caption: Sample converted romfont font module.


.. _bitmap-font-samples:

Bitmap Font Samples
^^^^^^^^^^^^^^^^^^^

8x8 Rom Fonts
"""""""""""""

.. figure:: _static/vga1_8x8.png
   :align: center

   vga1_8x8.py: 96 Character 8x8 Font

|

.. figure:: _static/vga2_8x8.png
   :align: center

   vga2_8x8.py: 256 Character 8x8 Font

|

8x16 Rom Fonts
""""""""""""""

.. figure:: _static/vga1_8x16.png
   :align: center

   vga1_8x16.py: 96 Character 8x16 Font

|

.. figure:: _static/vga2_8x16.png
   :align: center

   vga2_8x16.py: 256 Character 8x16 Font

|

16x16 Rom Fonts
"""""""""""""""

.. figure:: _static/vga1_16x16.png
   :align: center

   vga1_16x16.py: 96 Character 16x16 Thin Font

|

.. figure:: _static/vga1_bold_16x16.png
   :align: center

   vga1_bold_16x16.py: 96 Character 16x16 Bold Font

|

.. figure:: _static/vga2_16x16.png
   :align: center

   vga2_16x16.py: 256 Character 16x16 Thin Font

|

.. figure:: _static/vga2_bold_16x16.png
   :align: center

   vga2_bold_16x16.py: 256 Character 16x16 Bold Font

|

16x32 Rom Fonts
"""""""""""""""

.. figure:: _static/vga1_16x32.png
   :align: center

   vga1_16x32.py: 96 Character 16x32 Thin Font

|

.. figure:: _static/vga1_bold_16x32.png
   :align: center

   vga1_bold_16x32.py: 96 Character 16x32 Bold Font

|

.. figure:: _static/vga2_16x32.png
   :align: center

   vga2_16x32.py: 256 Character 16x32 Thin Font

|

.. figure:: _static/vga2_bold_16x32.png
   :align: center

   vga2_bold_16x32.py: 256 Character 16x32 Bold Font



True Type fonts
---------------

The True-Type fonts can be converted to any size as long as the widest character is 255 pixels or less. They are written using the write method.


True-Type Font Conversion
^^^^^^^^^^^^^^^^^^^^^^^^^

The `utils` directory contains the `font2bitmap.py` program used to convert True-Type font into bitmap font modules. Use the -h option to see details of the available options.  The `font2bitmap.py` program uses font handling classes from Dan Bader blog post on using freetype http://dbader.org/blog/monochrome-font-rendering-with-freetype-and-python and the negative glyph.left fix from peterhinch's font conversion program https://github.com/peterhinch/micropython-font-to-py.

The utility requires the python freetype module.

Example use:

- python3 utils/font2bitmap.py NotoSans-Regular.ttf 32 -s "0123456789ABCEDF"
- python3 utils/font2bitmap.py Chango-Regular.ttf 16 -c 0x20-0x7f


.. literalinclude:: truetype.py
   :linenos:
   :language: python
   :caption: Sample converted TrueType font module.
