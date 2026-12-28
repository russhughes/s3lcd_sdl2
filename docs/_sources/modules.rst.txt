Included modules
================

This inventory comes from ``help("modules")`` on both packaged desktop
interpreters. It lists unique import paths, including submodules. A package
initializer is listed under its package name. The running ``__main__`` script,
filesystem-only scripts and legacy aliases are excluded.

Use ``import sys`` and ``print(sys.implementation)`` to confirm that
``_build`` is ``'desktop'``. Use ``dir(random)`` after ``import random`` to
check for individual functions. The module name alone does not establish
which optional functions are enabled.

Both builds provide 113 import paths, including 35 fonts. Linux adds
11 more for a total of 124.

Time on Linux and Windows
-------------------------

The desktop profile reads the host UTC clock. Both ``time`` and ``utime``
count from 1 January 2000, as on the ESP32-S3. ``time.time()`` returns whole
seconds and ``time.time_ns()`` returns nanoseconds at microsecond resolution.
Add 946684800 to whole seconds to convert to a Unix timestamp. The access,
modification and change times in ``os.stat()`` use the same 2000 epoch as
``time.time()``. Pass ``os.stat(path)[8]`` directly to ``time.localtime()``
to get the UTC modification time. The files on disk keep their native
timestamps.

``localtime()`` and ``gmtime()`` both return eight UTC fields. The host time
zone and daylight saving settings have no effect. Pass an integer timestamp
or omit it to read the current time. ``mktime()`` accepts eight or nine
fields and ignores the optional daylight saving flag.

For programs shared with the ESP32-S3, keep dates within 1970 through 2099.
Both desktop builds use the Gregorian calendar beyond that range, including
the century rule that makes 2100 a common year. Outside the portable range,
the board can wrap timestamps or interpret leap years differently.

.. code-block:: python

   import time

   assert time.localtime(0) == (2000, 1, 1, 0, 0, 0, 5, 1)
   year, month, day, hour, minute, second, weekday, yearday = time.localtime()

For elapsed time, use ``ticks_diff()`` with ``ticks_ms()`` or ``ticks_us()``.
Tick counters wrap at ``2**30``. The desktop simulates ``ticks_cpu()`` at the
configured ``machine.freq()`` (240 MHz by default).

``sleep()`` takes seconds and truncates to whole milliseconds as on the
board. Use ``sleep_us()`` for shorter waits. All three sleep methods check
elapsed time on a monotonic clock after waking. Host scheduling can extend
a wait. Use the board for hardware timing measurements.

Shared modules
--------------

.. code-block:: text

   _asyncio  abc  argparse  array  asyncio  asyncio.core  asyncio.event
   asyncio.funcs  asyncio.lock  asyncio.stream  base64  binascii
   bisect  builtins  cbor2  cbor2._decoder  cbor2._encoder  cmath
   collections  collections.defaultdict  colorsys  contextlib  copy
   datetime  deflate  errno  fnmatch  framebuf  functools  gc  gzip
   hashlib  heapq  html  inspect  io  itertools  json  keyword  logging
   m5cores3  machine  marshal  math  micropython  operator  os  pathlib  platform
   pprint  random  re  s3lcd  s3raycast  select  shutil  stat  string
   string.templatelib  struct  sys  tarfile  tarfile.write  tempfile
   tft_buttons  tft_config  time  traceback  types  uasyncio
   ucontextlib  uctypes  unittest  uuid  vfs  weakref  websocket  zlib

Bundled font modules
--------------------

.. code-block:: text

   NotoSansMono_32  NotoSans_32  NotoSerif_32  greekc  greekcs  greekp
   greeks  inconsolata_16  inconsolata_32  italicc  italiccs  italict
   marker  meteo  music  romanc  romancs  romand  romanp  romans
   romant  scriptc  scripts  symbol  vga1_16x16  vga1_16x32  vga1_8x16
   vga1_8x8  vga1_bold_16x16  vga1_bold_16x32  vga2_16x16  vga2_8x16
   vga2_8x8  vga2_bold_16x16  vga2_bold_16x32

Linux additions
---------------

.. code-block:: text

   _thread  btree  cryptolib  ffi  mip  mip.__main__  requests  socket
   ssl  termios  tls

Feature differences
-------------------

Both packages include ``random.seed()`` with an optional integer seed,
``getrandbits``, ``randint``, ``randrange``, ``choice``, ``random`` and
``uniform``. Windows uses the host entropy source for automatic seeding.
Both also include ``asyncio`` tasks and timers, ``select.poll``, scheduling,
``math.factorial``, slice indices, regex groups and ``sys.getsizeof``.
Only the debug interpreter provides ``sys.settrace``. See :doc:`debugger`.

Linux has additional drivers for sockets, TLS, threads, terminal control,
FFI and BTree. The Windows package supports local async tasks, but lacks
the native socket layer needed for network streams. Both use the host
operating system for controller pairing.

These are MicroPython implementations. For example, the regex engine
does not support lookaround. The desktop profile omits ``textwrap``
because its patterns fail to compile.

The Python sources for frozen fonts and display helpers are in
``modules/`` and ``lib/``. To try edits without rebuilding, copy a module
beside the script that imports it. To change the built-in set, see
:doc:`building`.
