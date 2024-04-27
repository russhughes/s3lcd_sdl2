Building the firmware
=====================

See the MicroPython `Getting Started <https://docs.micropython.org/en/latest/develop/gettingstarted.html>`_
for more detailed information on building the MicroPython firmware.


Clone the Repositories
----------------------

.. code-block:: console

   $ git clone git@github.com:micropython/micropython.git
   $ git clone https://github.com/russhughes/s3lcd_sdl2.git

Compile the cross compiler if you haven't already

.. code-block:: console

   $ make -C micropython/mpy-cross

Change to the ESP32 port directory, and build the firmware

.. code-block:: console

   $ cd micropython/ports/unix

   $ make \
       USER_C_MODULES=USER_C_MODULES=/path/to/s3lcd_sdl2/ \
       FROZEN_MANIFEST=/path/to/s3lcd_sdl2/manifest.py \
       clean submodules all
