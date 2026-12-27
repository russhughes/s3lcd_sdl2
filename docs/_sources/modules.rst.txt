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

Both builds provide 112 import paths, including 35 fonts. Linux adds
11 more for a total of 123.

Shared modules
--------------

.. code-block:: text

   _asyncio  abc  argparse  array  asyncio  asyncio.core  asyncio.event
   asyncio.funcs  asyncio.lock  asyncio.stream  base64  binascii
   bisect  builtins  cbor2  cbor2._decoder  cbor2._encoder  cmath
   collections  collections.defaultdict  colorsys  contextlib  copy
   datetime  deflate  errno  fnmatch  framebuf  functools  gc  gzip
   hashlib  heapq  html  inspect  io  itertools  json  keyword  logging
   machine  marshal  math  micropython  operator  os  pathlib  platform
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
``math.factorial``, slice indices, regex groups, ``sys.settrace`` and
``sys.getsizeof``.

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
