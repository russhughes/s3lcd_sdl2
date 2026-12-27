Build and package MicroPython
=============================

The Makefile builds a native Linux interpreter and cross-compiles a
Windows x64 interpreter using MinGW. Each target includes ``s3lcd``,
``s3raycast`` and ``framebuf``. To run an existing package, start with
:doc:`index`.

Prepare the source tree
-----------------------

Place these three checkouts side by side and run the commands from
``s3lcd_sdl2``. Use the s3raycast checkout with ``raycast_examples/``
and the desktop launchers in ``unix/``.

.. code-block:: text

   workspace/
       micropython/   (v1.29.0)
       s3lcd_sdl2/
       s3raycast/

Both targets use Git, GNU Make, a host C compiler and Python 3.8 or newer.
Make builds the host ``mpy-cross`` compiler first. Initialize the shared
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

The Windows package has been tested under Wine with SDL dummy video.
Native Windows display and controller testing is pending.

Build both packages
-------------------

Run ``make`` or ``make all`` when both sets of dependencies are available.
To select the Windows SDK explicitly, use ``make all SDL2_DIR="$SDL"``.
Override ``MP`` or ``RAYCAST`` with the paths to other checkouts as needed.

Both targets refresh the runnable folders and archives in ``builds/``,
which Git ignores. Only the selected package files go into the archives.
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
names stay the same.

Display-only Unix build
~~~~~~~~~~~~~~~~~~~~~~~

To embed only the SDL driver in a standard Unix interpreter, run the
following after initializing the Unix dependencies. This command bypasses
the desktop packaging step. Supply the helper and font modules yourself
when running examples with this interpreter.

.. code-block:: sh

   make -C ../micropython/mpy-cross
   make -C ../micropython/ports/unix BUILD=build-sdlonly USER_C_MODULES="$PWD/src"

Legacy Visual Studio build
--------------------------

The separate Visual Studio 2022 fork has its own pinned driver and build
settings. Use the MinGW target above to build the shared desktop profile
from the current checkout. For the older fork, use the Visual Studio
Developer Command Prompt with the Desktop development with C++ workload
and SDL2 development files under ``C:\SDL2``.

.. code-block:: bat

   git clone https://github.com/russhughes/micropython_windows_s3lcd.git
   cd micropython_windows_s3lcd
   git submodule update --init lib/micropython-lib ports/windows/s3lcd_sdl2
   msbuild mpy-cross\mpy-cross.vcxproj /p:Configuration=Release
   cd ports\windows
   build.bat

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
