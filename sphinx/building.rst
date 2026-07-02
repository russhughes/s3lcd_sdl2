
=======================
Building the Executable
=======================

See the MicroPython `Getting Started <https://docs.micropython.org/en/latest/develop/gettingstarted.html>`_
for more detailed information on building the MicroPython firmware.

Prerequisites
=============

- git
- Python3
- Visual Studio and the C++ toolset.
  I used Microsoft Visual Studio Community 2022 (64-bit) and the Desktop development with C++ workload.
- SDL2 development libraries installed in ``C:\\SDL2``


Building the Windows Port
=========================


Visual Studio 2022 Developer Command Prompt
-------------------------------------------

Using the IDE
^^^^^^^^^^^^^

Open the ``micropython.vcxproj`` project file in the ``ports/windows`` directory, and then open the Developer Command Prompt for Visual Studio using Tools → Command Line → Developer Command Prompt.

Using a command window
^^^^^^^^^^^^^^^^^^^^^^

You can also run the `VsDevCmd.bat` script from a regular command window to set up the build environment.

.. code-block:: console

   > cmd.exe /k "%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat"

.. note::

   The following commands must be run in the Visual Studio Developer Command Prompt

Clone the Repository
--------------------

.. code-block:: console
   :linenos:

   git clone https://github.com/russhughes/micropython_windows_s3lcd.git
   cd micropython_windows_s3lcd
   git submodule update --init lib/micropython-lib
   git submodule update --init ports\windows\s3lcd_sdl2

Compile the cross compiler
--------------------------

.. code-block:: console

   msbuild mpy-cross\mpy-cross.vcxproj /p:Configuration=Release

Compile MicroPython
-------------------

.. code-block:: console
   :linenos:

   cd ports\windows
   build.bat

The executable ``micropython.exe`` will be in the ``build-dev`` directory.

Quick Test
----------

Set the MICROPYPATH environment variable so the MicroPython executable can find frozen and the configuration modules in the s3lcd_sdl2\lib directory.

.. code-block:: console

   set MICROPYPATH=.frozen;s3lcd_sdl2\lib

Run one of the sample programs

.. code-block:: console

   build-dev\micropython.exe s3lcd_sdl2\examples\hello.py


Building the Unix Port
======================

Clone the Repositories
----------------------

.. code-block:: console

   $ git clone git@github.com:micropython/micropython.git
   $ git clone https://github.com/russhughes/s3lcd_sdl2.git

Compile the cross compiler
--------------------------

.. code-block:: console

   $ make -C micropython/mpy-cross

Build the executable
--------------------

.. code-block:: console

   $ cd micropython/ports/unix

   $ make \
       USER_C_MODULES=USER_C_MODULES=/path/to/s3lcd_sdl2/ \
       FROZEN_MANIFEST=/path/to/s3lcd_sdl2/manifest.py \
       clean submodules all
