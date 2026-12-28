Build and package MicroPython
=============================

The Makefile builds standard and debug interpreters for Linux and
cross-compiles both for Windows x64 using MinGW. Each target includes ``s3lcd``,
``s3raycast`` and ``framebuf``. To run an existing package, start with
:doc:`index`.

Prepare the source tree
-----------------------

Clone the projects side by side. Skip existing checkouts. To reproduce a
release, check out its tag in the driver repository.

.. code-block:: sh

   git clone https://github.com/russhughes/s3lcd_sdl2.git
   git clone --branch v1.29.0 --depth 1 https://github.com/micropython/micropython.git
   git clone --branch v0.2.0 --depth 1 https://github.com/russhughes/s3raycast.git
   cd s3lcd_sdl2

Run the remaining commands from ``s3lcd_sdl2``.
The game checkout supplies ``raycast_examples/``
and ``desktop/package.txt``. This manifest lists the runtime files copied into
each archive, including the keyboard, controller and display adapters in
``desktop/``. Keep it up to date when changing game dependencies.
Run ``make all`` to refresh both archives and ``builds/SHA256SUMS``.
During upgrades the packager moves the retired ``unix/play.py``,
``unix/s3pad.py`` and ``unix/tft_config.py`` into a backup directory under
``NOTES/`` and prints its location. Distribute the fresh archives.

.. code-block:: text

   workspace/
       micropython/   (v1.29.0)
       s3lcd_sdl2/
       s3raycast/

Both targets use Git, GNU Make 4.3 or newer, patch, a host C compiler and Python 3.8 or newer.
Make builds the host ``mpy-cross`` compiler first. The desktop profile adapts
the three POSIX file timestamps in a build copy of MicroPython's
``extmod/vfs_posix.c``. If you upgrade MicroPython and the timestamp check
fails, review those conversions in ``desktop/mpconfigvariant.mk``.

Initialize the shared
library checkout even when building Windows alone.

.. code-block:: sh

   git -C ../micropython submodule update --init lib/micropython-lib

Building the Unix port
----------------------

Install pkg-config, SDL2 and libffi development files. On Ubuntu or Debian
the relevant packages include ``pkg-config``, ``libsdl2-dev`` and
``libffi-dev``. Initialize the Unix port dependencies and build.

.. code-block:: sh

   make -C ../micropython/ports/unix submodules
   make linux
   ./builds/s3lcd-linux-x86_64/micropython -c 'import s3lcd, s3raycast, framebuf'

The output directory uses the host architecture name. On x86-64 the
runnable folder is ``builds/s3lcd-linux-x86_64/`` and the archive is
``builds/s3lcd-linux-x86_64.tar.gz``.

Building for Windows x64 with MinGW
-----------------------------------

On Linux install the x86_64-w64-mingw32 GCC toolchain and binutils.
Extract the SDL2 MinGW development kit beside the checkouts. The following
commands use the tested SDL2 version. Adjust the path for your SDK.
``SDL2_DIR`` must contain ``include/SDL2``, ``lib`` and ``bin/SDL2.dll``.
Its parent must contain ``LICENSE.txt``.

.. code-block:: sh

   SDL="$PWD/../SDL2-2.30.12/x86_64-w64-mingw32"
   make windows SDL2_DIR="$SDL"

Extract ``builds/s3lcd-win64.zip`` on Windows. Keep ``SDL2.dll`` beside
``micropython.exe``. In Command Prompt, open the extracted
``s3lcd-win64`` directory and check the interpreter.

.. code-block:: bat

   micropython.exe -c "import s3lcd, s3raycast, framebuf, random; print(random.randint(1, 6))"

The Windows build replaces ``SDL2.dll`` by renaming a completed copy. This
keeps the previous DLL intact for programs already running under Wine.
The VS Code debugger and an Xbox controller were both tested successfully
on native Windows with v0.4.0. See :doc:`input` for controller setup.
Automated tests also covered both launch modes under Wine with SDL dummy video.

Build both packages
-------------------

Run ``make`` or ``make all`` when both sets of dependencies are available.
To select the Windows SDK explicitly, use ``make all SDL2_DIR="$SDL"``.
Override ``MP`` or ``RAYCAST`` with the paths to other checkouts as needed.

Both targets refresh the runnable folders and archives in ``builds/``,
which Git ignores. Only the selected package files go into the archives.
Both packages include the same VSIX, a platform-specific
``.vscode/launch.json``, ``demo.py``, ``Debugger.md`` and ``START-HERE.txt``.
Run ``make vscode`` to package the extension alone with Python 3.
See :doc:`examples` for launch commands and :doc:`modules` for the inventory.

Configure desktop features
--------------------------

Both ports select ``desktop/mpconfigvariant.h`` and
``desktop/mpconfigvariant.mk``. The header uses MicroPython's
``MICROPY_CONFIG_ROM_LEVEL_EVERYTHING`` preset with explicit desktop
settings. ``desktop/manifest.py`` selects portable Python libraries and
includes the root ``manifest.py`` for fonts and SDL helpers.
``desktop/manifest_linux.py`` adds the standard Unix port libraries.

Use a fresh build directory after changing compiler flags or switching
variants, for example ``make linux BUILD=build-desktop-test``. Windows
appends ``-frozen`` to the selected build directory to avoid mixing
object files compiled with different integer layouts. The final bundle
names stay the same. Each profile adds a final ``-standard`` or ``-debug``
suffix to its build directory. Only the debug profile applies
``desktop/frame_locals.patch`` to private build copies and enables tracing.
See :doc:`debugger` to install the VSIX and select a launch configuration.

Display-only Unix build
~~~~~~~~~~~~~~~~~~~~~~~

To embed only the SDL driver in a standard Unix interpreter, run the
following after initializing the Unix dependencies. This command bypasses
the desktop packaging step. Supply the helper and font modules yourself
when running examples with this interpreter.

.. code-block:: sh

   make -C ../micropython/mpy-cross
   make -C ../micropython/ports/unix BUILD=build-sdlonly USER_C_MODULES="$PWD/src"

Licenses and redistribution
---------------------------

Keep the complete ``licenses/`` folder with each desktop archive. It contains
the interpreter, driver, s3raycast and SDL2 licenses, plus notices for
bundled libraries, fonts and artwork. For an older release, keep the
supplemental notices from the same release alongside the archive.

* :download:`Driver MIT license <../LICENSE>` and :download:`driver notices <../licenses/driver.txt>`
* :download:`Runtime notices <../licenses/runtime.txt>` and :download:`Apache 2.0 <../licenses/Apache-2.0.txt>`
* :download:`Font and artwork credits <../licenses/artwork.txt>` and :download:`SIL Open Font License <../fonts/truetype/LICENSE_OFL.txt>`
* :download:`Documentation notices <../licenses/documentation.txt>`

The VGA font adaptations use `CC BY-SA 4.0 <https://creativecommons.org/licenses/by-sa/4.0/>`_.
The driver and the font data have separate licenses.

Rebuild this documentation
--------------------------

From the repository root, use a Python 3.11 or newer environment with the
documentation dependencies installed.

.. code-block:: sh

   python3 -m pip install -r sphinx/requirements.txt
   bash sphinx/update_docs.sh

The script builds the hand-edited sources in ``sphinx/``, treats warnings
as errors and copies successful HTML output to ``docs/``. Open
``docs/index.html`` locally. This step does not publish to a server.

Maintaining the drawing code
----------------------------

Each repository builds from its own copy of the drawing helpers. The
optional comparison requires both checkouts and the ``cmp`` utility.
Run it from the ``s3lcd_sdl2`` root after changing a shared header.

.. code-block:: sh

   make check-drawing
   # For a checkout elsewhere
   make check-drawing S3LCD=/path/to/s3lcd

The target reports the first difference and leaves both trees unchanged.

.. list-table::
   :header-rows: 1

   * - File in ``src/``
     - Responsibility
   * - ``s3lcd.c``
     - MicroPython bindings, SDL window, input and presentation
   * - ``s3lcd.h``
     - Port-specific display state and C declarations
   * - ``s3lcd_pixels.h``
     - RGB565 blending, clipping and buffer operations
   * - ``s3lcd_lines.h``
     - Line clipping, wrapping and shared endpoints
   * - ``s3lcd_fonts.h``
     - Glyph lookup, vector strokes and per-glyph coverage
   * - ``s3lcd_polygon.h``
     - Rotation, edge intersections, outlines and fills

Keep SDL window handling and ESP32 panel transfers in their respective
ports. After editing shared code, rebuild both desktop targets and the
affected board firmware. Compare RGB565 output for the same clipped lines,
wrapped text and rotated polygons, including translucent drawing.
Use ``SDL_VIDEODRIVER=dummy`` for headless checks. Test window input
interactively and measure transfer timing on the physical panel.
