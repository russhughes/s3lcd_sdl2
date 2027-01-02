"""Validate virtual device manifests and generate the C and Sphinx catalogs."""

import argparse
import json
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[1]
IDENTIFIER = re.compile(r"[a-z0-9][a-z0-9_-]*(?:[.][0-9]+)?")
FIELDS = set("schema id name config board aliases panel panel_mm shape wide_rotation "
             "orientations scene background lcd inputs artwork".split())


def validate_profile(folder, profile, names):
    """Validate one profile before using its data in C source or a bundle.

    Args:
        folder: Directory holding device.json and its backdrop.
        profile: Parsed manifest.
        names: Set of case-folded names already reserved by the catalog.

    Raises:
        ValueError: Unsupported metadata, conflicting IDs or invalid artwork.
        OSError: An asset could not be read.
    """
    if not isinstance(profile, dict) or set(profile) - {"gap_px", "corner_radius_px"} != FIELDS:
        raise ValueError("expected fields: " + ", ".join(sorted(FIELDS)))
    if type(profile["schema"]) is not int or profile["schema"] != 1:
        raise ValueError("unsupported device schema")
    if profile["id"] != folder.name or not IDENTIFIER.fullmatch(folder.name):
        raise ValueError("id must match the lowercase directory name")
    if not isinstance(profile["aliases"], list):
        raise ValueError("aliases must be a list")
    for name in [profile["id"], *profile["aliases"]]:
        if not isinstance(name, str) or not IDENTIFIER.fullmatch(name.lower()):
            raise ValueError("invalid device name or alias")
        if name.lower() in names:
            raise ValueError(f"duplicate device name or alias: {name}")
        names.add(name.lower())
    for field in ("board", "config"):
        value = profile[field]
        if field == "board" and value is None:
            continue
        if not isinstance(value, str) or not IDENTIFIER.fullmatch(value):
            raise ValueError(f"invalid {field}")
    if not isinstance(profile["name"], str) or not profile["name"].strip() or not profile["name"].isprintable():
        raise ValueError("name must be a nonempty single line")
    if type(profile["wide_rotation"]) is not int or profile["wide_rotation"] not in range(4):
        raise ValueError("wide_rotation must be 0, 1, 2 or 3")
    inputs = profile["inputs"]
    if not isinstance(inputs, list) or any(i not in ("keyboard", "controller") for i in inputs):
        raise ValueError("unsupported inputs")
    art = profile["artwork"]
    if (not isinstance(art, dict) or not isinstance(art.get("source"), str)
            or not art["source"].strip() or art.get("redistribution") not in ("review", "cleared")):
        raise ValueError("record artwork source and redistribution status")
    for field, length in (("panel", 2), ("scene", 2), ("lcd", 4)):
        values = profile[field]
        if (not isinstance(values, list) or len(values) != length
                or any(type(v) is not int or not 0 <= v <= 8192 for v in values)):
            raise ValueError(f"invalid {field} coordinates")
    width, height = profile["panel"]
    mm = profile["panel_mm"]
    if (not isinstance(mm, list) or len(mm) != 2
            or any(type(v) not in (int, float) or not 0 < v <= 1000 for v in mm)):
        raise ValueError("invalid panel_mm dimensions")
    if abs(mm[0] * height - mm[1] * width) > 0.03 * mm[1] * width:
        raise ValueError("physical and logical panel aspect ratios differ")
    sw, sh = profile["scene"]
    x, y, w, h = profile["lcd"]
    gap = profile.get("gap_px", 0)
    radius = profile.get("corner_radius_px", 0)
    if (type(radius) is not int or not 0 <= 2 * radius <= min(w, h)
            or (radius and (gap or profile["shape"] != "rectangle"))):
        raise ValueError("corner_radius_px must fit a continuous rectangular aperture")
    if type(gap) is not int or gap < 0 or (gap and (width % 2 or w % 2 or width <= height)):
        raise ValueError("gap_px requires two equal landscape display halves")
    if min(width, height, w, h) == 0 or x + w + gap > sw or y + h > sh:
        raise ValueError("LCD must have positive dimensions and fit the scene")
    if width == height:
        if profile["shape"] not in ("square", "round") or profile["orientations"] != ["square"] or w != h:
            raise ValueError("square and round panels require a square scene aperture and orientation")
    elif width < height or profile["shape"] != "rectangle" or profile["orientations"] != ["landscape"]:
        raise ValueError("expected a landscape rectangle or square panel")
    if abs(w * height - h * width) > max(width, height):
        raise ValueError("LCD and panel aspect ratios differ")
    asset = profile["background"]
    if not isinstance(asset, str) or not re.fullmatch(r"[a-z0-9_-]+\.bmp", asset):
        raise ValueError("background must be a local BMP filename")
    if {p.name for p in folder.iterdir()} != {"device.json", asset}:
        raise ValueError("expected only device.json and " + asset)
    image = folder / asset
    if image.is_symlink() or not image.is_file():
        raise ValueError("expected a regular background file")
    with image.open("rb") as stream:
        header = stream.read(54)
    if len(header) != 54 or header[:2] != b"BM":
        raise ValueError("invalid BMP header")
    offset, dib, bw, bh, planes, bits, compression = struct.unpack_from("<IIiiHHI", header, 10)
    if (dib < 40 or offset < 14 + dib or (bw, abs(bh), planes, bits, compression) != (sw, sh, 1, 24, 0)
            or image.stat().st_size < offset + ((sw * 3 + 3) // 4 * 4) * sh):
        raise ValueError("expected a complete uncompressed 24-bit BMP matching the scene")


def read_profiles(root):
    """Read the catalog in stable canonical ID order.

    Args:
        root: Repository root.

    Returns:
        Validated profile dictionaries.

    Raises:
        ValueError: Empty catalog or an invalid profile.
    """
    profiles = []
    names = set()
    for folder in sorted((root / "devices").iterdir()):
        if folder.name == "verification.json":
            continue
        manifest = folder / "device.json"
        if folder.is_symlink() or manifest.is_symlink() or not manifest.is_file():
            raise ValueError(f"expected a device directory with a manifest: {folder}")
        try:
            profile = json.loads(manifest.read_text(encoding="utf-8"))
            validate_profile(folder, profile, names)
        except ValueError as error:
            raise ValueError(f"{manifest}: {error}") from error
        profiles.append(profile)
    if not profiles:
        raise ValueError("empty device registry")
    return profiles


def render_device_page(profile):
    """Build a device reference with a runnable desktop preview.

    Args:
        profile: Validated registry entry.

    Returns:
        Complete Sphinx source for one device.
    """
    key = profile["id"]
    title = profile["name"]
    width, height = profile["panel"]
    mm_width, mm_height = profile["panel_mm"]
    wide = profile["wide_rotation"]
    tall = 1 - (wide & 1)
    if width == height and profile["board"] != "esp32-s3-lcd-1.28":
        tall = 0
    rgb = key in ("esp32-4848s040c_i", "t-rgb")
    default = 0 if rgb else wide
    rotations = "All four rotations" if width == height else "Landscape only"
    aliases = ", ".join(f"``{alias}``" for alias in profile["aliases"]) or "None"
    limits = []
    if profile["shape"] == "round":
        limits.append("The framebuffer is square. The circular mask hides the corners.")
    if rgb:
        limits.append("RGB profiles reject ``pipeline()`` and ``dma_buffers()``.")
    config = f"examples/configs/{profile['config']}/tft_config.py"
    base = "https://github.com/russhughes/s3lcd/blob/main"
    hardware = f"`Hardware configuration <{base}/{config}>`__"
    return f""".. Generated by utils/generate_devices.py. Edit {key}.inc for hardware notes.

{title}
{'=' * len(title)}

.. figure:: ../../images/virtual-devices/{key}.webp
   :alt: Stick Shred running on the virtual {title}
   :width: 100%

   Stick Shred on {title}

:Device ID: ``{key}``
:Aliases: {aliases}
:Display: {width} × {height} pixels ({profile['shape']})
:Active area: {mm_width} × {mm_height} mm
:Orientation: {rotations}. Default rotation {default}.
:Desktop constants: ``BOARD="{profile['board']}"``, ``WIDE={wide}``, ``TALL={tall}``
:Controls: {', '.join(profile['inputs'])} and SDL mouse coordinates

.. include:: {key}.inc

{hardware}

{' '.join(limits)}

Try the display
---------------

Save this as ``preview.py`` beside a virtual-device build of MicroPython.
The example draws a white line across the center. Press Escape to exit.

.. code-block:: python

   import s3lcd
   import tft_config
   import time

   lcd = tft_config.config(device="{key}", scale=1.0)
   lcd.init()
   try:
       lcd.fill(s3lcd.BLUE)
       lcd.hline(0, lcd.height() // 2, lcd.width(), s3lcd.WHITE)
       lcd.show()
       while lcd.poll() not in ("Quit", "Escape"):
           time.sleep_ms(10)
   finally:
       tft_config.deinit(lcd)

Run ``./micropython preview.py`` on Linux or ``.\\micropython.exe preview.py``
in PowerShell. For a program that calls ``tft_config.config()`` without
specifying a device or scale, select this board from the shell instead.
Replace ``game.py`` with your script.

**Linux**

.. code-block:: bash

   S3LCD_DEVICE={key} S3LCD_SCALE=1 ./micropython -X heapsize=8m game.py

**Windows PowerShell**

.. code-block:: powershell

   $env:S3LCD_DEVICE = "{key}"
   $env:S3LCD_SCALE = "1"
   .\\micropython.exe -X heapsize=8m game.py

See :doc:`/virtual_devices` for scaling and :doc:`/input` for controller mappings.
"""


def render_catalog(profiles):
    """Generate lookup data and a human-readable support table.

    Args:
        profiles: Validated profiles in ID order.

    Returns:
        Mapping of output filenames to generated text.
    """
    pages = {}
    header = ["// Generated by utils/generate_devices.py. Edit devices/*/device.json.",
              "static const s3lcd_device_t s3lcd_device_registry[] = {"]
    table = [".. Generated by utils/generate_devices.py.", "",
             ".. list-table:: Compiled virtual devices", "   :header-rows: 1", "",
             "   * - Device", "     - ID", "     - LCD", "     - Active area (mm)", "     - Inputs"]
    for profile in profiles:
        name = profile["id"]
        board = json.dumps(profile["board"]) if profile["board"] else "NULL"
        aliases = "".join(f'"{alias.lower()}\\0" ' for alias in profile["aliases"])
        width, height = profile["panel"]
        sw, sh = profile["scene"]
        width_mm, height_mm = profile["panel_mm"]
        lcd = "{" + ", ".join(map(str, profile["lcd"])) + "}"
        if profile["shape"] == "round":
            if width_mm != height_mm:
                raise ValueError("round panels require equal physical diameters")
            lcd += ", .round_panel = true"
        if profile.get("corner_radius_px"):
            lcd += ", .corner_radius_px = " + str(profile["corner_radius_px"])
        if profile.get("gap_px"):
            lcd += ", .gap_px = " + str(profile["gap_px"])
        header.extend(["    {", f'        .name = "{name}", .aliases = {aliases}"",',
                       f'        .board = {board}, .wide_rotation = {profile["wide_rotation"]},',
                       f'        .asset = "devices/{name}/{profile["background"]}",',
                       f"        .width = {width}, .height = {height},",
                       f"        .width_mm = {width_mm}, .height_mm = {height_mm},",
                       f"        .scene_width = {sw}, .scene_height = {sh},",
                       f"        .lcd = {lcd},", "    },"])
        pages[f"sphinx/devices/{name}.rst"] = render_device_page(profile)
        table.extend([f'   * - :doc:`/devices/{name}`', f"     - ``{name}``",
                      f"     - {width}×{height}", f"     - {width_mm} × {height_mm}",
                      "     - " + (", ".join(profile["inputs"]) or "None")])
    header.append("};")
    return {**pages, "src/s3lcd_registry.h": "\n".join(header) + "\n",
            "sphinx/device_catalog.inc": "\n".join(table) + "\n"}


def generate(root=ROOT, check=False):
    """Update the tracked outputs or check their contents without writing.

    Args:
        root: Repository root.
        check: Fail instead of updating stale files.

    Returns:
        The validated profiles for packaging.

    Raises:
        ValueError: Invalid profiles or stale generated files in check mode.
        OSError: An input or output file is inaccessible.
    """
    profiles = read_profiles(root)
    for filename, text in render_catalog(profiles).items():
        path = root / filename
        if path.exists() and path.read_text(encoding="utf-8") == text:
            continue
        if check:
            raise ValueError(f"{filename} is stale. Run make devices")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(text.encode("utf-8"))
    return profiles


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="verify generated files without changing them")
    try:
        generate(check=parser.parse_args().check)
    except (ValueError, OSError) as error:
        parser.exit(1, f"Device registry: {error}\n")
