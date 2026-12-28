"""Run a desktop MicroPython script under the S3LCD VS Code adapter."""

from array import array
import json
import math
import sys
import time
import select

try:
    from s3lcd import Display, Pin, _debug_fields
except ImportError:
    # Older desktop builds can still show the native type's public members.
    _debug_fields = None

try:
    from s3lcd import _debug_buffer_format
except ImportError:
    # Older builds cannot distinguish writable views or typed array formats.
    _debug_buffer_format = None

EXCEPTION_HISTORY_LIMIT = 8
BUFFER_TYPES = (bytearray, memoryview, array)
INDEXED_TYPES = (list, tuple) + BUFFER_TYPES


def receive():
    """Read one adapter command from the reserved input pipe."""
    line = sys.stdin.readline()
    if not line:
        raise SystemExit
    return json.loads(line)


def send(message):
    """Write a tagged debugger record without mixing it with script stdout."""
    sys.stderr.write(marker + json.dumps(message) + "\n")
    sys.stderr.flush()


def stack(frame):
    """Collect live frames down to the script entry point."""
    frames = []
    while frame is not None:
        frames.append(frame)
        if frame is root:
            break
        frame = frame.f_back
    return frames


def describe(value):
    """Preview simple values without invoking application repr methods."""
    kind = type(value)
    if kind in (str, bytes):
        return repr(value[:200]) + ("..." if len(value) > 200 else "")
    if kind in INDEXED_TYPES or kind in (dict, set):
        return "<%s, length %d>" % (kind.__name__, len(value))
    if value is None or kind in (bool, int, float):
        return repr(value)
    return "<%s>" % kind.__name__


def children(value):
    """Return stored children and their display style without calling properties."""
    kind = type(value)
    if kind in INDEXED_TYPES:
        return value, "indexed"
    if kind is dict:
        return value, "keys"
    if value is None or kind in (str, bytes, bool, int, float, set):
        return None, None
    if kind is range:
        return {"start": value.start, "stop": value.stop, "step": value.step}, "fields"
    fields = getattr(value, "__dict__", None)
    if type(fields) is dict:
        if kind in (type, type(sys)):
            return fields, "fields"
        return fields, "attributes"
    if _debug_fields is not None:
        fields = _debug_fields(value)
        if fields is not None:
            return fields, "native"
    # Read the native type table directly. Calling dir(value) or resolving
    # each member on the instance can invoke getters or consume device input.
    return getattr(kind, "__dict__", None), "type"


def native_writable(owner, fields):
    """List driver-backed settings available in the current device state."""
    if type(owner) is Pin:
        return ("pull", "key_bind", "mouse_bind")
    if type(owner) is not Display:
        return ()
    names = ["title"] if fields["initialized"] else []
    if not fields["pipeline_active"]:
        names.extend(("rotation", "inversion_mode"))
        if not fields["rgb_bus"]:
            names.extend(("scroll_top", "scroll_rows", "scroll_offset"))
            if fields["initialized"]:
                names.extend(("idle_mode", "dma_buffers"))
    return names


def set_native(owner, name, value):
    """Apply a validated driver setting and return its normalized value."""
    # The replacement expression itself may have changed the display state.
    fields = _debug_fields(owner)
    if name not in native_writable(owner, fields):
        raise ValueError("Native field is read-only in the current device state")
    if type(owner) is Pin:
        if name == "pull":
            owner.set_pull(value)
        elif name == "key_bind":
            owner.bind_key(value)
        else:
            owner.bind_mouse(value)
    elif name in ("inversion_mode", "idle_mode"):
        if type(value) not in (bool, int) or value not in (0, 1):
            raise ValueError("Expected True or False")
        getattr(owner, name)(value)
    elif name in ("scroll_top", "scroll_rows"):
        top = value if name == "scroll_top" else fields["scroll_top"]
        rows = value if name == "scroll_rows" else fields["scroll_rows"]
        owner.vscrdef(top, rows, fields["height"] - top - rows)
    elif name == "scroll_offset":
        owner.vscsad(fields["scroll_top"] + value)
    else:
        # Only the allowlisted title, rotation and dma_buffers methods remain.
        getattr(owner, name)(value)
    return _debug_fields(owner)[name]


def buffer_format(owner):
    """Return the writable numeric format and element size, or None."""
    if type(owner) is bytearray:
        return ("B", 1)
    if _debug_buffer_format is not None:
        return _debug_buffer_format(owner)
    return None


def set_buffer_element(owner, index, value):
    """Validate one numeric assignment and return the stored representation."""
    fmt = buffer_format(owner)
    if fmt is None:
        raise ValueError("Buffer is read-only or its format is unsupported")
    code, size = fmt
    if code in "fd":
        if type(value) not in (int, float, bool):
            raise TypeError("Expected a numeric value")
        # Check narrowing to float32 before touching the original buffer.
        if code == "f" and math.isfinite(value) and not math.isfinite(array(code, [value])[0]):
            raise OverflowError("Value exceeds the float32 range")
    else:
        if type(value) not in (int, bool):
            raise TypeError("Expected an integer")
        # MicroPython 1.29 can silently truncate out-of-range integers.
        signed = code in "bhilq"
        limit = 1 << (8 * size - int(signed))
        low = -limit if signed else 0
        if not low <= value < limit:
            raise ValueError("Expected an integer from %d to %d" % (low, limit - 1))
    owner[index] = value
    return owner[index]


def variable(name, value, objects):
    """Describe one entry and retain expandable values for this stop only."""
    members, style = children(value)
    if not members:
        return [name, describe(value), None, None, 0, False]
    # Keep expression results alive while paused. Read their fields again on
    # expansion because a later expression can change the object.
    identity = id(value)
    if identity not in objects:
        # Dictionary labels are previews. Retain the corresponding real keys
        # across paged requests instead of parsing the labels as Python code.
        objects[identity] = (value, {} if style == "keys" else None)
    if type(value) in BUFFER_TYPES:
        editable = buffer_format(value) is not None
    else:
        editable = type(value) in (list, dict) or style in ("attributes", "native")
    # String IDs preserve pointer precision across the JSON connection.
    return [name, describe(value), str(identity), style, len(members), editable]


def key_label(key, index):
    """Distinguish dictionary keys while avoiding user-defined repr methods."""
    if type(key) is tuple:
        parts = [describe(part) for part in key[:8]]
        if len(key) > 8:
            parts.append("...")
        return "[%d] (%s)" % (index, ", ".join(parts))
    label = describe(key)
    if key is None or type(key) in (bool, int, float):
        return label
    if type(key) in (str, bytes) and len(key) <= 200:
        return label
    return "[%d] %s" % (index, label)


def entries(members, style, command, objects, keys=None, writable=None):
    """Read one requested page of indexed elements, keys or attributes."""
    indexed = style == "indexed"
    requested = command.get("filter")
    if requested and requested != ("indexed" if indexed else "named"):
        return []
    start = command.get("start", 0)
    count = command.get("count", 0)
    end = min(len(members), start + count) if count else len(members)
    if indexed:
        return [variable("[%d]" % i, members[i], objects) for i in range(start, end)]

    result = []
    for i, (key, value) in enumerate(members.items()):
        if i >= end:
            break
        if i < start:
            continue
        if style == "keys":
            name = key_label(key, i)
            keys[name] = key
        elif type(key) is str:
            name = key
        else:
            continue
        entry = variable(name, value, objects)
        if writable is not None:
            entry.append(name not in writable)
        result.append(entry)
    return result


def child_target(command, objects):
    """Resolve a displayed element or stored Python instance attribute."""
    owner, keys = objects[int(command["key"])]
    name = command["name"]
    if type(owner) is list or type(owner) in BUFFER_TYPES:
        if name.startswith("[") and name.endswith("]"):
            index = int(name[1:-1])
            if index >= 0 and name == "[%d]" % index:
                return item_target(owner, index)
        raise ValueError("Index is no longer available")
    if type(owner) is dict:
        if name in keys:
            return item_target(owner, keys[name])
        raise ValueError("Dictionary key is no longer available")
    return attribute_target(owner, name)


def item_target(owner, key):
    """Validate an existing item before evaluating the replacement."""
    if type(owner) is dict:
        if key not in owner:
            raise ValueError("Dictionary key is no longer available")
        return owner, key, "keys"
    if type(owner) in BUFFER_TYPES:
        if buffer_format(owner) is None:
            raise ValueError("Buffer is read-only or its format is unsupported")
    elif type(owner) is not list:
        raise ValueError("These entries are read-only")
    if type(key) not in (int, bool) or not -len(owner) <= key < len(owner):
        raise ValueError("Index is no longer available")
    return owner, key, "indexed"


def attribute_target(owner, name):
    """Check an instance attribute or a driver-backed debugger field."""
    members, style = children(owner)
    if style == "native" and name in native_writable(owner, members):
        return owner, name, style
    if style == "attributes" and name in members:
        return owner, name, style
    raise ValueError("Attribute is missing or read-only")


def set_variable(command, frame, objects):
    """Evaluate the replacement in the selected frame and update a live value."""
    if isinstance(frame, SavedFrame):
        raise ValueError("Uncaught exception snapshots are read-only")
    scope = command["scope"]
    name = command["name"]
    local_values = getattr(frame, "f_locals", {})
    if scope == "assignment" and "owner" not in command:
        is_local = frame.f_code.co_name != "<module>" and name in local_values
        scope = "locals" if is_local else "globals"
    if scope == "children":
        owner, key, style = child_target(command, objects)
    elif scope == "assignment":
        owner = eval(command["owner"], frame.f_globals, local_values)
        if "index" in command:
            index = eval(command["index"], frame.f_globals, local_values)
            owner, key, style = item_target(owner, index)
        else:
            owner, key, style = attribute_target(owner, name)
    elif scope in ("locals", "globals"):
        if scope == "locals" and not hasattr(frame, "f_setlocal"):
            raise ValueError("Rebuild the desktop interpreter to edit locals")
        namespace = local_values if scope == "locals" else frame.f_globals
        if name not in namespace:
            raise ValueError("Variable is no longer bound")
    else:
        raise ValueError("Unknown variable scope")

    operator = command.get("operator", "=")
    if operator != "=":
        if operator not in ("+=", "-=", "*=", "/=", "//=", "%=", "**=", "<<=", ">>=", "&=", "|=", "^="):
            raise ValueError("Unsupported assignment operator")
        # Resolve the target once, before any side effects of the right side.
        if scope in ("locals", "globals"):
            current = namespace[name]
        elif style in ("attributes", "native"):
            current = children(owner)[0][key]
        else:
            current = owner[key]
    value = eval(command["value"], frame.f_globals, local_values)
    if operator != "=":
        # Let MicroPython apply its in-place semantics, including list aliases.
        # Only the allowlisted operator enters the statement source.
        operands = {"left": current, "right": value}
        exec("left " + operator + " right", operands)
        value = operands["left"]
    if scope == "locals":
        frame.f_setlocal(name, value)
    elif scope == "globals":
        namespace[name] = value
    elif style == "native":
        value = set_native(owner, key, value)
    elif style == "indexed":
        if type(owner) is list:
            owner[key] = value
        else:
            value = set_buffer_element(owner, key, value)
    elif style == "keys":
        if key not in owner:
            raise ValueError("Dictionary key was removed during evaluation")
        owner[key] = value
    else:
        setattr(owner, key, value)
        # A custom setter can transform the assigned value.
        value = owner.__dict__[key]
    return [variable(name, value, objects)]


def inspect_values(command, frames, objects):
    """Resolve a scope, a paused-frame expression or a displayed child."""
    scope = command["scope"]
    if "value" in command:
        return set_variable(command, frames[command["inspect"]], objects)
    if scope == "children":
        owner, keys = objects[int(command["key"])]
        members, style = children(owner)
        writable = native_writable(owner, members) if style == "native" else None
        return entries(members, style, command, objects, keys, writable)
    selected = frames[command["inspect"]]
    namespace = selected.f_globals
    if scope == "locals":
        namespace = selected.f_locals
    elif scope == "evaluate":
        expression = command["expression"]
        local_values = getattr(selected, "f_locals", {})
        # Implicit requests such as editor hovers must not execute user code.
        if command.get("context") in (None, "watch", "repl"):
            value = eval(expression, namespace, local_values)
        elif expression in local_values:
            value = local_values[expression]
        elif expression in namespace:
            value = namespace[expression]
        else:
            return []
        return [variable(expression, value, objects)]
    return entries(namespace, "fields", command, objects)


def pause(frame, reason, breakpoint=None, exception=None, saved=None):
    """Serve inspection requests until the adapter resumes execution."""
    frames = saved if saved is not None else stack(frame)
    objects = {}
    attributes = dir(frames[0])
    send({"reason": reason, "breakpoint": breakpoint, "exception": exception,
          "hasLocals": "f_locals" in attributes, "canSetLocal": "f_setlocal" in attributes,
          "frames": [
        [f.f_code.co_filename, f.f_lineno, f.f_code.co_name] for f in frames
    ]})
    while True:
        command = receive()
        if command.get("pumpDisplay"):
            if display_pump is not None:
                display_pump()
            send({"displayPumped": True})
            continue
        # A stop can race an update sent while the adapter still saw "running".
        if "update" in command or "pause" in command:
            continue
        if "inspect" not in command:
            configure(command, frames)
            return
        try:
            values = inspect_values(command, frames, objects)
            send({"id": command["id"], "values": values})
        except BaseException as error:
            # Even a call that raises SystemExit should leave the target paused.
            send({"id": command["id"], "error": error_message(error)})


def error_message(error):
    """Format a debugger error even if its custom string conversion fails."""
    message = type(error).__name__
    try:
        detail = str(error)
        if detail:
            message += ": " + detail[:500]
    except BaseException:
        pass
    return message


def update_breakpoints(files):
    """Share counters and compiled conditions across paths and resumes."""
    global breaks, breakpoint_states
    active = {}
    breaks = {}
    for filename, specs in files.items():
        lines = {}
        for spec in specs:
            key = spec["id"]
            if key not in active:
                if key in breakpoint_states:
                    active[key] = breakpoint_states[key]
                else:
                    spec["hits"] = 0
                    active[key] = spec
            lines.setdefault(spec["line"], []).append(active[key])
        breaks[filename] = lines
    breakpoint_states = active


def hit_matches(op, hits, count):
    """Test a validated hit-count rule against the one-based visit count."""
    if op == "%":
        return hits % count == 0
    if op == ">=":
        return hits >= count
    if op == "<=":
        return hits <= count
    if op == ">":
        return hits > count
    if op == "<":
        return hits < count
    if op == "!=":
        return hits != count
    return hits == count


def logpoint(frame, spec, condition_error):
    """Render matching logpoints without pausing on expression errors."""
    output = []
    failed = condition_error is not None
    if failed:
        output.append("Logpoint condition failed: " + condition_error)
    else:
        local_values = None
        for part in spec["log"]:
            if isinstance(part, str):
                output.append(part)
                continue
            try:
                if local_values is None:
                    local_values = getattr(frame, "f_locals", {})
                if "code" not in part:
                    part["code"] = compile(part["expression"], "<logpoint>", "eval")
                output.append(str(eval(part["code"], frame.f_globals, local_values)))
            except BaseException as error:
                failed = True
                output.append("<%s: %s>" % (part["expression"], error_message(error)))
    send({"log": "".join(output), "error": failed,
          "file": frame.f_code.co_filename, "line": frame.f_lineno})


def check_breakpoint(frame, spec):
    """Count a line visit and evaluate the condition in the target frame."""
    spec["hits"] += 1
    if spec["op"] and not hit_matches(spec["op"], spec["hits"], spec["count"]):
        return None
    hit = {"id": spec["id"], "hits": spec["hits"]}
    if spec["condition"]:
        try:
            if "code" not in spec:
                spec["code"] = compile(spec["condition"], "<breakpoint>", "eval")
            if not eval(spec["code"], frame.f_globals, getattr(frame, "f_locals", {})):
                return None
        except BaseException as error:
            hit["error"] = error_message(error)
    if "log" in spec:
        logpoint(frame, spec, hit.get("error"))
        return None
    return hit


def configure(command, frames):
    """Select the frames eligible for the next step and update breakpoints."""
    global mode, targets, filters
    filters = command.get("filters", [])
    mode = command["mode"]
    targets = frames[1:] if mode == "stepOut" else frames
    update_breakpoints(command["breaks"])


class SavedFrame:
    """Keep source positions and namespaces without accessing an unwound VM stack."""

    def __init__(self, frame):
        """Snapshot bindings while the original activation is live."""
        self.f_code = frame.f_code
        self.f_lineno = frame.f_lineno
        self.f_globals = frame.f_globals
        values = getattr(frame, "f_locals", None)
        if values is not None:
            self.f_locals = values


def exception_stop(frame, error, saved=None):
    """Report a live raise or a confirmed escape from the target script."""
    info = {"type": type(error).__name__, "message": error_message(error),
            "uncaught": saved is not None}
    pause(frame, "exception", exception=info, saved=saved)


class ExceptionRecord:
    """Track one exception as it propagates through the original callers."""

    def __init__(self, frame, error):
        """Save live frame data only when waiting for an uncaught exception."""
        self.error = error
        self.origin = id(frame)
        self.line = frame.f_lineno
        frames = stack(frame)
        self.callers = [id(f) for f in frames[1:]]
        self.saved = None if "raised" in filters else [SavedFrame(f) for f in frames]


def on_exception(frame, error):
    """Remember the origin across propagation and nested cleanup handlers."""
    if error is None:
        return
    for previous in exceptions:
        if previous.error is error:
            if id(frame) in previous.callers:
                return
            if id(frame) == previous.origin and frame.f_lineno != previous.line:
                return  # rethrow from an exception handler or finally block
            # A loop can explicitly raise the same instance again.
            exceptions.remove(previous)
            break

    # A finally block may handle another error before the original resumes
    # unwinding. Bound retention of objects referenced by caught exceptions.
    if len(exceptions) >= EXCEPTION_HISTORY_LIMIT:
        exceptions.pop(0)
    exceptions.append(ExceptionRecord(frame, error))
    if "raised" in filters:
        exception_stop(frame, error)


def trace(frame, event, arg):
    """Handle line and exception events from the target script."""
    global root, last_poll, filters
    if root is None:
        root = frame
    if event == "exception" and filters:
        # MicroPython 1.29 supplies None as the trace argument.
        on_exception(frame, sys.exc_info()[1])
    if event == "line":
        if poller and time.ticks_diff(time.ticks_ms(), last_poll) >= 10:
            last_poll = time.ticks_ms()
            while poller.poll(0):
                command = receive()
                if "pause" in command:
                    pause(frame, "pause")
                    return trace
                filters = command.get("filters", filters)
                update_breakpoints(command["update"])
        filename = frame.f_code.co_filename.replace("\\", "/")
        lines = breaks.get(filename)
        hit = None
        if lines:
            for spec in lines.get(frame.f_lineno, ()):
                hit = check_breakpoint(frame, spec) or hit
        if hit:
            pause(frame, "breakpoint", hit)
        elif mode == "entry":
            pause(frame, "entry")
        elif mode == "stepIn" or (mode in ("next", "stepOut") and frame in targets):
            pause(frame, "step")
    return trace


def main():
    """Compile the target with its original filename and script namespace."""
    global marker, root, poller, last_poll, breakpoint_states
    global exceptions, display_pump
    exceptions = []
    marker, program = sys.argv[1:3]
    sys.argv[:] = sys.argv[2:]
    sys.path[0] = program[:program.rfind("/")]
    with open(program) as source:
        code = compile(source.read(), program, "exec")
    namespace = {"__name__": "__main__", "__file__": program}
    root = None
    # Windows select does not support anonymous pipes.
    poller = None
    if sys.platform == "linux":
        poller = select.poll()
        poller.register(sys.stdin, select.POLLIN)
        last_poll = time.ticks_ms()
    breakpoint_states = {}
    initial = receive()
    configure(initial, [])
    display_pump = None
    if initial.get("keepDisplayResponsive"):
        try:
            from s3lcd import _debug_pump
        except ImportError:
            pass
        else:
            display_pump = _debug_pump
            display_pump()
    if initial.get("reportStart"):
        send({"started": True, "displayEnabled": display_pump is not None})
    del initial
    sys.settrace(trace)
    try:
        exec(code, namespace)
    except Exception as error:
        # Only the script boundary can confirm that no handler caught it.
        sys.settrace(None)
        if "uncaught" in filters:
            for record in exceptions:
                if record.error is error and record.saved:
                    exception_stop(None, error, record.saved)
                    break
        raise
    finally:
        sys.settrace(None)


main()
