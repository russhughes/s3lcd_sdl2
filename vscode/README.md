# S3LCD MicroPython Debugger

Run a saved Python file with the S3LCD desktop MicroPython interpreter in VS Code. The extension uses Node's built-in modules and the interpreter's `sys.settrace` hook.

## Install a Windows or Linux test kit

Use desktop VS Code 1.85 or newer. The 0.16.0 kits include both interpreters, the extension and ready-to-use launch configurations.

- **Windows x64** — Extract all of `S3LCD-Windows-0.16.0.zip`. Open the inner `S3LCD-Windows` folder in VS Code. Keep `SDL2.dll` beside both executables in `runtime`. In PowerShell run `.\runtime\micropython.exe demo.py`.
- **Linux x86-64** — Extract with `tar -xzf S3LCD-Linux-0.16.0.tar.gz`. Open `S3LCD-Linux` in VS Code and run `./runtime/micropython demo.py` in its terminal. Use a graphical session with SDL2 and libffi installed.

The demo should show three circles for about four seconds. Open **Extensions** with **Ctrl+Shift+X**, choose **… → Install from VSIX…**, select `s3lcd-debug-0.16.0.vsix` in the kit and reload if prompted.

### First breakpoint

1. Open `demo.py` and click beside `sizes[1] = radius` on line 11.
2. In **Run and Debug** (**Ctrl+Shift+D**) choose **S3LCD: Test circles** and press **F5**. If you see `debugpy` or a missing `s3lcd` module, check that you selected the S3LCD configuration. The Python editor's run button can launch CPython.
3. Select `draw` in **Call Stack**. Under **Variables → Locals** check that `radius` is `30`. Add `tft.width()` to **Watch** and check for `320`.
4. In **Debug Console** (**Ctrl+Shift+Y**) enter `radius = 45`. Press **F10** and inspect `sizes[1]`. Press **F5** to see the larger green circle.
5. After the demo exits, press **Ctrl+F5**. Expect no breakpoint and the original radii `[20, 30, 20]`.

To try your own script in the kit, open the saved file and choose **S3LCD: Current file**. For a source checkout or a separate workspace, use the setup below.

## Set up a source checkout

Install the local package with **Extensions → … → Install from VSIX…** and select `builds/s3lcd-debug-0.16.0.vsix`. To build the package from source with the VS Code extension packaging tool installed, run `vsce package --allow-missing-repository --skip-license --out ../builds/s3lcd-debug-0.16.0.vsix` from this directory. For development, launch `code --extensionDevelopmentPath="$PWD/vscode" .` from the repository root.

Open the repository root in VS Code. In **Run and Debug**, create a launch configuration for **S3LCD MicroPython** or add this entry to the `configurations` array in `.vscode/launch.json`.

```json
{
    "name": "S3LCD: Current file",
    "type": "s3lcd",
    "request": "launch",
    "program": "${file}",
    "stopOnEntry": true
}
```

### Run or debug

Select the S3LCD configuration in **Run and Debug**. VS Code selects the executable automatically.

| Action | Linux | Windows |
| --- | --- | --- |
| F5 (Start Debugging) | `micropython-debug` | `micropython-debug.exe` |
| Ctrl+F5 (Run Without Debugging) | `micropython` | `micropython.exe` |

F5 starts the trace runner. Ctrl+F5 starts the script directly, ignoring breakpoints, `stopOnEntry` and `keepDisplayResponsive`. Both interpreters include the desktop display driver and frozen modules. Only the debug build includes tracing, local-variable metadata and native debugger helpers.

Build with `make linux` or `make windows`, or extract the new bundle with both executables. The extension defaults to `builds/s3lcd-linux-x86_64` on Linux x64 and `builds/s3lcd-win64` on Windows. For another workspace, set `interpreter` to the standard executable. F5 finds the debug executable in the same directory. Custom wrapper names are used as configured. Set `debugInterpreter` to override the F5 path independently. Both paths can be absolute or relative to the workspace.

The working directory defaults to the script's directory. Set `cwd` to change it and `args` to pass an array of strings.

On Windows, the interpreter may also open a console window. When stopped on entry, continue past display initialization and the first `show()` to see the rendered frame. By default SDL event processing pauses at breakpoints.

If a session closes unexpectedly, open **View → Output** and choose **S3LCD Debugger**. The log includes the executable, script path, startup progress, program output, stops and exit status. Check for private data before sharing it.

## Keep the display responsive while paused

Add `"keepDisplayResponsive": true` to the desired S3LCD launch configuration in `.vscode/launch.json`. For example, the last two properties can be

```json
    "stopOnEntry": true,
    "keepDisplayResponsive": true
```

The default is `false`. This option requires the updated desktop MicroPython interpreter with `s3lcd._debug_pump`. Earlier builds issue a debugger warning and continue with ordinary pauses.

While stopped, the debugger periodically pumps SDL events on the interpreter thread and redraws each visible window from its last presented texture. Unshown framebuffer edits remain invisible until the program calls `show()`. After initialization or a rotation that replaces the texture, present a frame before expecting a preview. Long-running console evaluations can delay repaints.

The debugger leaves queued events for the application, including close requests. SDL can still update live keyboard, mouse and controller state, coalesce events or fill the queue during a long pause. Time continues to pass. Leave the option off when testing input timing.

## Try the arcs example

Open `examples/arcs.py`, click the gutter beside `delay_ms = tft.show(_FRAME_TIME)`, then press **F5**. Press **F5** again to continue from entry to the breakpoint. Use **F10** to step over, **F11** to step in, and **Shift+F11** to step out. At the breakpoint, expand **Variables → Locals** to see `start_angle` and `end_angle`. Select a different frame under **Call Stack** to inspect its variables. Script output appears in the Debug Console.

## Logpoints

Right-click the gutter beside `delay_ms = tft.show(_FRAME_TIME)` in `examples/arcs.py` and select **Add Logpoint**. Enter this message and continue with **F5**.

```text
Angle {start_angle} to {end_angle}, display {tft.width()} x {tft.height()}
```

Each matching visit prints a line in the **Debug Console** and execution continues. Expressions use the current frame’s locals and globals. Use `{{` and `}}` to print literal braces. For example, `{{angle}} = {end_angle}` prints `{angle} = 45` when the angle is 45.

Conditions and hit counts filter visits before the message is evaluated. A failed expression prints its error inline while the remaining expressions still run. A failed condition prints an error and skips the message. Unmatched braces and empty expressions are flagged when you set the logpoint.

Use side-effect-free expressions. Each visit can call methods and format values, so frequent logging can slow an animation. MicroPython sometimes reports the final line of a loop during setup, before the loop variable is assigned. If that happens, move the logpoint to an earlier line inside the loop body.

## Exception breakpoints

Open **Run and Debug → Breakpoints** and check the exceptions you want to inspect. Both options start off.

- **Raised Exceptions** pauses at the raise site before a handler runs. Press **F5** to let the program handle the error.
- **Uncaught Exceptions** waits until an exception escapes the script. The debugger shows the saved stack and local bindings from the raise site. The stack has already unwound, so continuing or stepping finishes the program with its original error and traceback.

When both are enabled, the debugger stops once at the raise site. The exception type and message appear with the stop. Use **Call Stack**, **Variables**, **Watch** and **Debug Console** to inspect the selected frame.

These options cover runtime exceptions reported by MicroPython’s trace hook. Entry-script compilation errors and normal termination through `sys.exit()` do not trigger them. Saved locals are shallow snapshots, so cleanup code can change referenced objects and globals. The debugger tracks the eight most recent exceptions to preserve origins across nested handlers. Longer cleanup sequences can lose the original location.

## Conditional breakpoints and hit counts

Right-click a breakpoint in the gutter and select **Edit Breakpoint**. Choose **Expression** to enter a MicroPython condition such as `end_angle >= 90 and tft.width() > 0` in `examples/arcs.py`. The debugger evaluates it before executing the line, with access to that frame’s locals and globals. Use expressions without side effects. A condition error pauses execution and reports the file, line and error in the Debug Console.

Choose **Hit Count** to stop on specific visits to a line.

| Hit count | When execution pauses |
| --- | --- |
| `5` or `== 5` | Only the fifth visit |
| `>= 5` | The fifth visit and every visit afterward |
| `% 5` | Every fifth visit |
| `< 5` | The first four visits |

Use positive integers. The debugger also accepts `=`, `!=`, `>` and `<=`. Every line visit increments the counter, starting at one. When both filters are set, the debugger checks the hit count first and evaluates the expression only on matching visits. Stepping can still pause on a line whose breakpoint filters did not match.

Counts persist across continues, steps and changes to other breakpoints. Editing a breakpoint’s filters, removing and re-adding it, or restarting debugging resets its count.

## Evaluate expressions

While paused, select a frame in **Call Stack**. Add an expression with **Watch → +** for repeated evaluation, or type it in the **Debug Console** and press Enter to evaluate it once. At the breakpoint in `examples/arcs.py`, try `tft.width()`, `radii[0]` or `tft.width() * tft.height()`.

The debugger uses MicroPython’s `eval()` with the selected frame’s locals and globals. Expressions can access attributes (`obj.attr`), index containers (`items[0]`), call methods and combine values. Expand a returned container or object to inspect its children. Syntax and runtime errors appear in the debugger while the script stays paused. The Debug Console also accepts single assignments while paused.

**Watch expressions run again when VS Code refreshes them.** Calls and property getters can change program state, consume input or block execution. Use side-effect-free expressions in Watch. Hover requests only look up names.

## Edit variables

While stopped at a live frame, select it in **Call Stack**. In **Variables**, right-click a variable or an expanded entry under **Locals** or **Globals**, select **Set Value**, enter a MicroPython expression and press Enter. Enter only the replacement expression. For example, try `90`, `end_angle + 5`, `False`, `"new title"` or `[1, 2, 3]`. Quote string literals.

The debugger evaluates the expression in the selected frame, looking up locals before globals. The panel you chose determines which binding changes, even when a local and global have the same name. You can edit parameters, caller locals and captured variables. Functions sharing a captured variable see the same update. Execution resumes with the changed values, though a later assignment in the program can overwrite them.

Expand a list, dictionary or Python instance to edit an existing element, value or stored attribute in place. For example, if `players[0].stats["score"]` is visible, expand `players`, `[0]` and `stats`, then use **Set Value** on `'score'` and enter `100`. All references to the same object see the change. You can also replace a whole container by editing its parent variable.

Dictionary edits preserve the original key, including its type. Tuple entries, class and module member listings, and saved uncaught-exception frames are read-only. You can still edit a mutable list nested inside a tuple. Invalid expressions report an error. Calls within an expression and custom attribute setters can have side effects.

Local edits require a desktop interpreter built with `frame.f_setlocal`. Rebuild with `make linux` or `make windows` if Locals is read-only. Global edits use the selected module’s dictionary.

### Assign values in the Debug Console

Select a live frame in **Call Stack**, open **Debug Console**, type one assignment and press Enter. In `examples/arcs.py`, try these commands one at a time while stopped at `tft.show`.

```python
start_angle = 0
end_angle = start_angle + 90
end_angle += 5
```

The console shows the stored value and refreshes the debugger’s variables. A bare name updates the selected frame’s local or captured variable first, then an existing global. To edit a shadowed global, select the module frame or use **Globals**.

Use the same writable targets as Watch, including nested entries such as `players[i].stats["score"] += 1`, buffer elements such as `data[0] |= 0x80`, and writable native fields such as `tft.rotation = 1`. Augmented assignments evaluate the target once. Calls in indexes and replacement expressions can have side effects.

Assignments require an existing target. Creating names, unpacking, chained assignments, slices and multiple statements are unsupported. Comparisons such as `x == 3` still return a result without assigning. Saved uncaught-exception frames are read-only.

### Edit Watch expressions

While paused, select a live frame in **Call Stack**. In **Watch**, right-click an expression, choose **Set Value**, type the replacement expression and press Enter. For example, set `end_angle` to `end_angle + 5`. The Watch entry keeps its original expression. You can also expand a watched value and edit its writable children.

Watch looks up names in the selected frame’s locals first, then globals. To change a global hidden by a local, use **Globals**. You can edit existing names, stored instance attributes, and list, dictionary or writable buffer elements. Paths can combine attributes and indexes, as in `players[i].stats["score"]`. The debugger resolves the path again when you edit it, so use indexes without side effects.

Computed results such as `x + 1` and `tft.width()`, slices, and immutable elements are read-only. To change a computed result, edit one of its inputs.

### Edit buffer elements

In **Locals** or **Globals**, expand a `bytearray`, writable `memoryview` or numeric `array.array`. Right-click an index such as `[0]`, choose **Set Value** and enter a value or expression such as `0xFF`. Editing a sliced view changes the corresponding element in the backing buffer.

Bytearray elements accept integers from 0 to 255. Typed integer buffers use the element’s signedness and width. Out-of-range integers are rejected. Floating-point buffers show the value stored after rounding.

Views of immutable data such as `bytes` are read-only. Editing memory views and arrays requires a desktop interpreter with `s3lcd._debug_buffer_format`. Rebuild with `make linux` or `make windows` if needed.

## Expand variables

Click the arrow beside a value in **Locals**, **Globals** or **Watch**. For example, expand `radii` in `examples/arcs.py` to see each radius by index. Lists and tuples show indexed elements, dictionaries show values by key, and Python objects show stored attributes from `__dict__`. String keys appear in quotes so you can distinguish them from numeric keys.

Children load one level at a time. VS Code can request ranges of large sequences. Expanding variables skips property getters and custom `__repr__` methods. Empty containers appear as leaves. Stepping or continuing releases the previous stop’s references.

## Native objects

At the breakpoint in `examples/arcs.py`, expand `tft` under **Locals**. Right-click `title`, select **Set Value** and enter `"Debug display"`. The debugger uses the driver’s public methods and reads back the resulting state. Both `s3lcd.Display` and `s3lcd.ESPLCD` support these edits in **Locals** and **Globals**.

| Field | Example value | Behavior |
| --- | --- | --- |
| `title` | `"Debug display"` | Changes the open SDL window’s title. |
| `rotation` | `1` | Applies the driver’s rotation, updates dimensions and resets scrolling. Redraw the display after rotation. |
| `inversion_mode`, `idle_mode` | `True` | Accepts booleans or `0` and `1`. Idle mode requires an initialized non-RGB display. |
| `dma_buffers` | `2` | Accepts `1` or `2` on initialized non-RGB displays. |
| `scroll_top`, `scroll_rows` | `8` | Keeps the other field unchanged, recomputes the bottom margin and resets the offset. Reduce the row count before increasing the top margin on a full-height region. |
| `scroll_offset` | `3` | Sets an offset relative to the scroll region’s top. The driver wraps it within the region. |
| Virtual pin `pull` | `machine.Pin.PULL_UP` | Uses the pin’s pull configuration. |
| Virtual pin `key_bind`, `mouse_bind` | `"Space"`, `1` | Accepts an SDL key name or scancode for the keyboard and a button number for the mouse. Enter `0` to unbind. |

Scrolling requires a non-RGB display. During a drawing pipeline only the window title can be edited on the display. Derived values such as width and framebuffer size, lifecycle flags, and the pin ID stay read-only. Rebuild the interpreter with `make linux` or `make windows` if you only see the type’s methods.

Bytearrays, memory views and arrays expand by index. Ranges show start, stop and step. For other native objects without an instance dictionary, the debugger shows constants and methods from the type’s dictionary when available. It does not invoke the methods or expose private C memory.

## Limits

- Only lines with MicroPython line events can stop. The adapter accepts requested lines without validating executable locations. Compiled constants and comments may be skipped.
- Rebuild the desktop interpreter with `make linux` or `make windows` to enable Locals. Older interpreters without `frame.f_locals` show Globals only.
- For functions compiled from Python source, `frame.f_locals` returns a fresh, shallow dictionary of bound arguments, local variables and captured names. Changing dictionary entries does not change VM slots. A frame that has left the active call stack returns an empty dictionary. The built-in `locals()` is unchanged.
- Frozen and precompiled `.mpy` functions expose only named arguments preserved in their bytecode. Module frames show just Globals.
- Linux checks for Pause and breakpoint updates at Python line events about every 10 ms. On Windows set breakpoints before launch or while stopped. Pause during execution requires Linux.
- The debugger reserves stdin. Scripts that read stdin or change the trace hook can interrupt debugging. SDL event handling also pauses unless `keepDisplayResponsive` is enabled. Stop ends the interpreter immediately and can skip cleanup.
