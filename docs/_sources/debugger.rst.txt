Debug MicroPython in VS Code
============================

Use **S3LCD MicroPython** in desktop VS Code 1.85 or newer to debug a
saved Python script on Windows x64 or Linux x86-64. The script runs on
your computer. You do not need a connected board, a separate Python
installation or Microsoft's Python debugger to use the prebuilt kit.

.. list-table::
   :header-rows: 1

   * - Action
     - Windows
     - Linux
   * - **F5** — Start Debugging
     - ``micropython-debug.exe``
     - ``micropython-debug``
   * - **Ctrl+F5** — Run Without Debugging
     - ``micropython.exe``
     - ``micropython``

Both executables include ``s3lcd``. The debug build adds line tracing,
local variable access and native inspection. Ctrl+F5 runs the script
directly and ignores breakpoints.

Choose your starting point
--------------------------

* **Test kit** — Download the
  `Windows ZIP <https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.4.0/S3LCD-Windows-0.16.0.zip>`_
  or `Linux tarball <https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.4.0/S3LCD-Linux-0.16.0.tar.gz>`_
  for debugger version 0.16.0. Each includes a VSIX, both executables in ``runtime/``,
  ``demo.py`` and ``.vscode/launch.json``. Follow the platform steps below.
* **Source checkout or standalone runtime** — Install the
  `standalone VSIX <https://github.com/russhughes/s3lcd_sdl2/releases/download/v0.4.0/s3lcd-debug-0.16.0.vsix>`_
  and follow :ref:`debugger-custom-workspace`. The driver release and debugger have
  separate version numbers. An older archive with only one interpreter
  needs upgrading for automatic selection.

Windows x64
-----------

1. In File Explorer, use **Extract All** on
   ``S3LCD-Windows-0.16.0.zip``. Keep ``SDL2.dll`` beside both executables
   in ``runtime``.
2. In VS Code, choose **File → Open Folder**. Select the inner
   ``S3LCD-Windows`` folder containing ``demo.py`` and ``.vscode``.
3. Open **Terminal → New Terminal** and run these checks in PowerShell.

.. code-block:: powershell

   .\runtime\micropython.exe -c "import sys, s3lcd; print(hasattr(sys, 'settrace'))"
   .\runtime\micropython-debug.exe -c "import sys, s3lcd; print(hasattr(sys, 'settrace'))"
   .\runtime\micropython.exe demo.py

Expect ``False``, then ``True``, then three colored circles for about four
seconds. Continue with :ref:`debugger-install-vsix`.

Linux x86-64
------------

Use a graphical desktop with SDL2 and libffi installed. On Ubuntu 24.04
the runtime packages are ``libsdl2-2.0-0`` and ``libffi8``. From the
directory containing the kit, run the following commands.

.. code-block:: sh

   tar -xzf S3LCD-Linux-0.16.0.tar.gz
   cd S3LCD-Linux
   ./runtime/micropython -c "import sys, s3lcd; print(hasattr(sys, 'settrace'))"
   ./runtime/micropython-debug -c "import sys, s3lcd; print(hasattr(sys, 'settrace'))"
   ./runtime/micropython demo.py

Expect ``False``, then ``True``, then three colored circles for about four
seconds. In VS Code select **File → Open Folder** and open
``S3LCD-Linux``. If the shell reports *Permission denied*, check the
execute bits with ``ls -l runtime/micropython*``. Restore missing bits with
``chmod +x runtime/micropython runtime/micropython-debug``.

.. _debugger-install-vsix:

Install the extension
---------------------

1. Open **Extensions** with **Ctrl+Shift+X**. Select **… → Install from VSIX…**
   and choose ``s3lcd-debug-0.16.0.vsix`` in the extracted folder.
2. Reload the window if prompted. Check that **S3LCD MicroPython Debugger**
   is enabled in the workspace.
3. Open **Run and Debug** with **Ctrl+Shift+D**. Select
   **S3LCD: Test circles** from the dropdown beside the green arrow.
   Use this arrow or **F5**. The Python extension's **Run Python File**
   button can launch CPython instead.

For an upgrade, install the new VSIX and keep both matching executables
together. On Windows, update the accompanying DLL too.

First session
-------------

1. Open ``demo.py``. Click the gutter beside ``sizes[1] = radius``
   (line 11 in the kit). A red dot marks the breakpoint. Press **F5**.
2. The window shows three circles. Execution stops **before** the assignment.
   Select ``draw`` in **Call Stack** and expand **Variables → Locals**.
   Check that ``radius`` is ``30``. Expand ``sizes`` to see the bytearray.
3. In **Watch**, select **+** and add ``tft.width()`` and ``sizes[1]``.
   Expect ``320`` and ``30``.
4. Open the **Debug Console** with **Ctrl+Shift+Y** and enter
   ``radius = 45``. The local changes immediately. Press **F10** to
   execute the assignment. Now ``sizes[1]`` is also ``45``.
5. Press **F5** to continue. The green circle grows when the program
   presents the next frame. The console prints
   ``Circle radii: [20, 45, 20]``.
6. After the program exits, press **Ctrl+F5**. The same file runs through
   the breakpoint and prints ``Circle radii: [20, 30, 20]``. The previous
   change affected only the paused process.

Use **F10** to step over a call, **F11** to step into a Python function,
**Shift+F11** to step out and **Shift+F5** to stop. On Windows set breakpoints
before starting or while stopped. Linux also supports **Pause** and changing
breakpoints during execution.

.. _debugger-custom-workspace:

Use your own project
--------------------

In the kit, open your saved ``.py`` file and select **S3LCD: Current file**.
This configuration stops on entry. Press **F5** again to continue to your
breakpoint. To use another folder, open it as a workspace and add the
configuration below to ``.vscode/launch.json``. If the file already exists,
append the entry to its ``configurations`` array.

.. code-block:: json

   {
       "version": "0.2.0",
       "configurations": [
           {
               "name": "S3LCD: Current file",
               "type": "s3lcd",
               "request": "launch",
               "program": "${file}",
               "interpreter": "${workspaceFolder}/runtime/micropython.exe",
               "stopOnEntry": true,
               "keepDisplayResponsive": false
           }
       ]
   }

* **Windows** — Use the example with both executables and ``SDL2.dll``
  in ``runtime/``, or point ``interpreter`` at the extracted ``micropython.exe``.
* **Linux** — Set ``interpreter`` to ``${workspaceFolder}/runtime/micropython``
  or the path to your extracted ``micropython``.
* **Repository root** — Omit ``interpreter``. The adapter looks in
  ``builds/s3lcd-win64/`` or ``builds/s3lcd-linux-x86_64/``. Open
  ``examples/arcs.py`` and set a breakpoint on
  ``delay_ms = tft.show(_FRAME_TIME)``.

F5 finds the debug executable beside the standard one. Set
``debugInterpreter`` for a separate F5 path. Relative paths start at the
workspace root. The working directory defaults to the script's folder.
Use ``cwd`` to override it and ``args`` for a list of script arguments.

Building from source
~~~~~~~~~~~~~~~~~~~~

Follow :doc:`building` to generate the two executables with ``make linux``
or ``make windows``. The VSIX is a separate build. With the VS Code extension
packaging tool ``vsce`` installed, run these commands from the repository
root after building a platform.

.. code-block:: sh

   cd vscode
   vsce package --allow-missing-repository --skip-license --out ../builds/s3lcd-debug-0.16.0.vsix

Install the resulting VSIX from ``builds/`` using the Extensions menu.
When cross-compiling on Linux, copy the VSIX and ``s3lcd-win64.zip`` to
Windows. Extract the runtime ZIP and configure the interpreter path above.

Inspect and change values
-------------------------

**Variables** and **Watch** use the frame selected in **Call Stack**.
Module frames show only **Globals**. Choose a Python function to see
**Locals**. Expand containers, Python objects and native displays to see
their children. Frozen and precompiled functions may expose only arguments.

Right-click an editable variable or Watch path such as ``sizes[0]``, choose
**Set Value**, and enter a replacement expression such as ``radius + 5``.
Computed results such as ``tft.width()`` are read-only. The Debug Console
accepts expressions and single assignments to existing writable targets,
including ``radius += 5``. Watch expressions can run repeatedly. Avoid calls
that consume input or change state.

For **conditional breakpoints**, right-click a breakpoint and choose
**Edit Breakpoint**. In ``arcs.py``, try ``end_angle >= 90`` at the
``tft.show`` line, or use the hit count ``% 5`` to stop every fifth visit.
Use **Add Logpoint** with ``Angle {end_angle}`` to print without pausing.
Under **Breakpoints**, enable **Raised Exceptions** to inspect a live raise
or **Uncaught Exceptions** to inspect a read-only snapshot after an error
escapes the script.

Troubleshooting
---------------

**No module named s3lcd**
   Check **View → Output → S3LCD Debugger** for the executable path.
   If you see ``python.exe``, ``python3`` or ``debugpy`` in the launch
   command, select an S3LCD configuration and use **F5**. The desktop
   interpreter has ``s3lcd`` built in. An editor import warning alone can
   come from a separate Python language server.

**No launch configuration, no Locals or an immediate exit**
   Open the folder containing ``.vscode/launch.json``. Verify the extension
   is enabled and both interpreter checks give the expected results.
   Check **View → Output → S3LCD Debugger** for the working directory,
   startup errors and exit status. For Locals, stop inside a function with
   **F5** and select its frame.

**Blank or unresponsive SDL window**
   Continue past ``init()`` and the first ``show()``. On Linux, check
   that ``SDL_VIDEODRIVER`` is not set to ``dummy`` for interactive use.
   SDL event processing pauses by default. Set ``keepDisplayResponsive``
   to ``true`` and restart debugging to repaint the last presented frame
   while stopped. Input state can change and real time continues to pass.
   Pending framebuffer changes appear after the next ``show()``.
