Display and button configuration
================================

The frozen ``tft_config`` helper opens a 320 × 240 landscape display with
``config(WIDE)`` or a 240 × 320 portrait display with ``config(TALL)``.
Call ``init()`` on the returned object. For other dimensions or scaling,
construct ``s3lcd.Display`` directly. Call the display's own ``deinit()``
when done. The module-level ``tft_config.deinit`` is a compatibility stub.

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

