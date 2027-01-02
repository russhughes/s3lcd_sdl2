Display and button configuration
================================

The frozen ``tft_config`` helper opens a 320 × 240 landscape display with
``config(WIDE)`` or a 240 × 320 portrait display with ``config(TALL)``.
Call ``init()`` on the returned object. For other dimensions or scaling,
construct ``s3lcd.Display`` directly. Call the display's own ``deinit()``
when done. The module-level ``tft_config.deinit`` is a compatibility stub
for ordinary windows.

Select a virtual board with ``S3LCD_DEVICE`` or the ``device`` keyword.
After a successful virtual ``tft_config.config()`` call, read
``tft_config.BOARD``, ``tft_config.WIDE`` and ``tft_config.TALL`` for the
selected board. A failed selection or an LCD-only window leaves them
unchanged. Call ``tft_config.deinit(lcd)`` to close a particular virtual
display. Closing the latest one restores the startup settings and detaches
the gamepad. Closing an older one leaves the current selection intact.

The T-Display-S3 and T-Embed open at 320 × 170. The T-Display-S3 Pro
opens at 480 × 222 and the T-Display-S3 AMOLED at 536 × 240. The WT32-SC01 Plus
opens at 480 × 320. The ESP32-S3-BOX and T-HMI open at 320 × 240.
The LilyGO T-Dongle-S3 opens at 160 × 80 with ``WIDE`` set to 1.
The LilyGO T-Touch Bar LCD opens at 320 × 40 with ``WIDE`` set to 1.
Its helper uses software rotation and ``dual_cs=(14, 13)``.
The LilyGO T-Track opens at 294 × 126 with ``WIDE`` set to 1.
The LilyGO T-QT Pro FN4R2 opens at 128 × 128 and the Waveshare
ESP32-S3-Touch-LCD-1.54 opens at 240 × 240. Both profiles use rotation 0
for ``WIDE`` and ``TALL``.

The Waveshare ESP32-S3-Touch-LCD-1.69 opens at 280 × 240 with
``WIDE`` set to 1. The rounded bezel also clips pointer input.

The Waveshare ESP32-S3-LCD-1.28 uses a round 240 × 240 display.
Its ``gc9a01`` hardware configuration sets ``WIDE`` to 0 and ``TALL`` to 1.
Both device names select ``BOARD = "esp32-s3-lcd-1.28"``.

The LilyGO T-RGB H583 opens at 480 × 480 with a circular viewport.
Both ``WIDE`` and ``TALL`` are 0. The helper uses an RGB bus.
The Guition ESP32-4848S040C_I opens at 480 × 480 with rotation 0 by
default. Its ``WIDE`` and ``TALL`` values are 1 and 0. For compatibility,
both RGB helpers accept ``double_buffer``, ``zero_copy``, ``dirty_tracking``,
``freq`` and ``bounce_buffer_lines``. These hardware settings have no effect
on SDL presentation. Both profiles use ``RGB_BUS``. Present frames with
``show()``. RGB displays reject ``dma_buffers()`` and ``pipeline()``.

At launch the environment sets ``WIDE`` to 0 for ESP32-S3-BOX, 3 for
T-Embed and 1 for the T-Display models, T-HMI and WT32-SC01 Plus.
The desktop ``s3pad.Gamepad`` adapter polls the latest virtual display's
keyboard and SDL controller. Use arrows for directions, Enter for A, Backspace for B,
Space for X, Y for Y, Q/E for bumpers, Escape for Menu and Tab for View.

The ``tft_buttons.Buttons`` helper maps the arrow keys, Space and Tab to
virtual inputs. See :doc:`input` for direct SDL keyboard and gamepad access.

lib/tft_config.py
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

.. literalinclude:: ../lib/tft_config.py
   :language: python
   :linenos:
   :lines: 1-


lib/tft_buttons.py
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

.. literalinclude:: ../lib/tft_buttons.py
   :language: python
   :linenos:
   :lines: 1-

