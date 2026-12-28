Demos and games
===============

Run a demo from the extracted folder with ``./micropython -X heapsize=8m``
on Linux or ``micropython.exe -X heapsize=8m`` in Windows Command Prompt,
followed by its relative path. Keep the example directories intact so
scripts can find nearby images, sprite sheets and fonts.

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Try this
     - Script
   * - Draw text in random colors
     - ``examples/hello.py``
   * - Read mouse and keyboard events
     - ``examples/paint.py``
   * - Draw timed animation
     - ``examples/arcs.py``
   * - Load a JPEG file
     - ``examples/jpg_tests/jpg_logo.py``
   * - Decode a JPEG sprite sheet
     - ``examples/toasters_jpg/toasters_jpg.py``
   * - Save a PNG crop
     - ``examples/png_tests/png_write.py`` writes ``hello.png`` beside the script.
   * - Inspect a glyph in the terminal
     - ``examples/font_decode.py``

The display and button helpers are frozen into both packages. See
:doc:`configs` to adapt the window size or key mappings.

Play the games
--------------

Both games use `s3raycast <https://github.com/russhughes/s3raycast>`_.

**Crystal Run** opens a 960 × 640 maze window. Use W to walk and A or D
to turn. Collect the crystal and reach the arch. Press R to replay after
winning or Q to quit.
Follow the `Crystal Run tutorial <https://github.com/russhughes/s3raycast/blob/main/docs/tutorial.md>`_
to build the game step by step.

**The Sunless Vault** opens a 1280 × 896 window. Connect an Xbox controller
or use the keyboard. A or Enter starts play. Move with WASD, look with the
arrows, attack with Space and guard with Q. Esc opens the menu. See
:doc:`input` for the full mapping. Checkpoints use the prefix
``.s3raycast-vault`` in the user profile or home directory.
The `Sunless Vault player guide <https://github.com/russhughes/s3raycast/blob/main/docs/sunless-vault.md>`_
covers combat, quests and saving your progress.

.. list-table::
   :header-rows: 1

   * - Game
     - Linux terminal
     - Windows launcher
   * - Crystal Run
     - ``./crystal-run``
     - ``Crystal Run.cmd``
   * - The Sunless Vault
     - ``./vault``
     - ``The Sunless Vault.cmd``

The game sources live in ``raycast_examples/``. Vault starts through
``desktop/play.py`` on both platforms, using its own display and gamepad
adapters. The display demos live in ``examples/``.

Example source code
-------------------

.. toctree::
   :maxdepth: 1
   :glob:

   examples/*
