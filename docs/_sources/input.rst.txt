Xbox, keyboard and mouse
========================

An Xbox controller was tested successfully on native Windows with v0.4.0.

Connect an Xbox controller by USB or pair it through the operating system,
then click the SDL window. No MicroPython BLE driver is needed. Choose
one polling method per window. All three consume the same SDL event queue.
Start polling before the first ``show()`` if you need the earliest events.

* ``controls()`` samples a controller and keyboard together for real-time games.
* ``poll()`` returns immediately with a key name, ``None`` if idle,
  or ``"Quit"`` after a close request. Held-key repeats are ignored.
* ``poll_event()`` returns one event tuple per call and raises ``SystemExit``
  on SDL quit. Use it to track individual key and mouse transitions.

Controller samples
------------------

Call ``lcd.controls()`` once per frame. It opens the first controller
recognized by SDL2, releases a disconnected pad and scans again when
a controller is attached. It returns an 11-item tuple in this order.

.. list-table::
   :header-rows: 1
   :widths: 26 74

   * - Fields
     - Meaning
   * - ``name``
     - Controller name or ``None``. Keyboard controls remain available.
   * - ``buttons``
     - Bit mask of held buttons plus button-down events since the previous poll.
   * - ``lx, ly, rx, ry``
     - Left and right stick axes from −32768 to 32767. Left and up are negative.
   * - ``lt, rt``
     - Left and right trigger pressure from 0 to 32767. All axes are zero without a controller.
   * - ``keys``
     - List of SDL scancode names, including held keys and new presses.
   * - ``close``
     - True for the sample that consumed a close request. Save it if you need confirmation.
   * - ``focus``
     - True when the SDL window has keyboard focus. The application decides whether to pause.

Each SDL button index becomes a mask with ``1 << index``. For example,
``buttons & 4`` tests X. In The Sunless Vault, ``desktop/s3pad.py`` also
maps the following keys to controller actions.

.. list-table::
   :header-rows: 1
   :widths: 34 25 41

   * - Xbox input
     - SDL button index
     - Vault keyboard control
   * - A, B, X, Y
     - 0, 1, 2, 3
     - Enter or E, Backspace or M, Space, H
   * - View, Guide, Menu
     - 4, 5, 6
     - Tab, unmapped, Esc
   * - Left and right stick clicks
     - 7, 8
     - Unmapped
   * - Left and right bumpers
     - 9, 10
     - Q and F
   * - D-pad up, down, left, right
     - 11, 12, 13, 14
     - Up and Down for lists
   * - Left stick, right stick
     - Axes
     - WASD to move, arrows to look
   * - Right trigger
     - Axis
     - Left Shift to sprint

Try the controller
------------------

Move the dot with the left stick. Press A or Space to change its color
once per press. Close the window or press Escape to exit. A dead zone
filters small movements around the stick center.

.. code-block:: python

   import s3lcd, time

   lcd = s3lcd.Display(320, 170, 2, title="Controller test")
   lcd.init()
   previous = False
   green = True
   try:
       while True:
           name, buttons, lx, ly, rx, ry, lt, rt, keys, close, focus = lcd.controls()
           if close or "Escape" in keys:
               break
           pressed = bool(buttons & 1) or "Space" in keys
           if focus and pressed and not previous:
               green = not green
           previous = pressed
           x = 160 + (lx // 256 if focus and abs(lx) > 6000 else 0)
           y = 85 + (ly // 512 if focus and abs(ly) > 6000 else 0)
           lcd.fill()
           lcd.fill_circle(x, y, 8, s3lcd.GREEN if green else s3lcd.YELLOW)
           lcd.show()
           time.sleep_ms(16)
   finally:
       lcd.deinit()

If ``name`` stays ``None``, check whether the operating system sees the
controller and whether it is still connected to another device. Reconnect
it while the sample runs. Vault pauses on disconnect or loss of focus.
Release held keys and buttons before pressing Enter or A to resume.
The keyboard remains available while a controller is disconnected.

Detailed events
---------------

``poll_event()`` returns ``None`` when the queue is empty. Compare
``event[0]`` with the constants from ``s3lcd``. Always check the event
type before reading additional fields.

* ``SDL_KEYDOWN`` and ``SDL_KEYUP`` return ``(type, key_name, modifiers)``.
  Test the modifier mask with constants such as ``KMOD_SHIFT``.
* ``SDL_MOUSEMOTION`` returns ``(type, x, y, dx, dy, button_mask)``.
  Positions and deltas are scaled to logical pixels.
* ``SDL_MOUSEBUTTONDOWN`` and ``SDL_MOUSEBUTTONUP`` return
  ``(type, x, y, button)``. Compare the button with ``SDL_BUTTON_LEFT``,
  ``SDL_BUTTON_MIDDLE`` or ``SDL_BUTTON_RIGHT``.
* For ``SDL_MOUSEWHEEL``, ``event[:4]`` contains the type, horizontal
  delta, vertical delta and direction. Wheel deltas are independent of
  window scale. The four remaining fields contain ``None``.
* Other events return ``(type,)``. ``SDL_QUIT`` raises ``SystemExit``.

For a virtual device, ``get_mouse()`` and mouse events report logical
LCD coordinates. A position outside the display returns (-1, -1).

For an ordinary window, ``get_mouse()`` returns the last window coordinates cached by automatic
event processing in ``show()``. When using manual polling, read mouse
coordinates from motion events instead.

Virtual pins
------------

.. py:class:: s3lcd.Pin(id=0, mode=Pin.IN, pull=Pin.PULL_NONE, *, value=0, alt=0)

   The packaged interpreters also expose this class as ``machine.Pin``.
   Map an input pin to a key or mouse button. The ID labels the virtual
   pin. Output writes have no effect. See :doc:`configs` for the supplied
   button mappings.

.. py:method:: s3lcd.Pin.bind_key(key)
               s3lcd.Pin.bind_mouse(button)

   Supply a key name or numeric SDL scancode, or a mouse button number.
   Zero clears a binding. A key binding takes priority over a mouse binding.

.. py:method:: s3lcd.Pin.value()

   Read an integer input level. For a simple active-high button use
   ``pin = s3lcd.Pin(0)`` followed by ``pin.bind_key("Space")``.
   A bound pin refreshes SDL input state when read. Calling ``pin()``
   is equivalent to ``pin.value()``. Continue polling for window events.

   .. code-block:: python

      import s3lcd
      from machine import Pin

      fire = Pin(0, Pin.IN, Pin.PULL_UP)
      fire.bind_key("Space")
      back = Pin(1, Pin.IN, Pin.PULL_UP)
      back.bind_mouse(s3lcd.SDL_BUTTON_LEFT)
      # Both inputs read 1 when released and 0 when pressed.

.. py:method:: s3lcd.Pin.init(mode=Pin.IN, pull=Pin.PULL_NONE)
               s3lcd.Pin.set_pull(pull)
               s3lcd.Pin.info()
               s3lcd.Pin.deinit()

   ``init`` can change the pull setting. ``info()`` returns
   ``(pull, scancode, mouse_button)``. ``deinit()`` is a compatibility
   call. Use ``Pin.PULL_UP`` for active-low input. Use ``Pin.PULL_DOWN``,
   ``Pin.PULL_NONE`` or ``None`` for active-high input. The constructor,
   ``init()`` and ``set_pull()`` use the same values.
