"""
This module provides a simple configuration function for creating a display
object with the correct settings for running the examples.

It also includes a helper that changes the working directory to the program’s
directory when passed __FILE__. This makes it easier to load fonts and other
resources stored next to the example scripts.
"""

import os
import s3lcd

TFA = 0
BFA = 0
_DEFAULT = object()
_virtual_display = None


def _board_settings(profile):
    """Resolve hardware constants for a virtual display.

    Args:
        profile: Device information tuple or None for a plain window.

    Returns:
        Board identifier and the wide and tall rotation indices.
    """
    if profile is None:
        return None, 1, 0
    name, width, height = profile
    board, wide = s3lcd._device_config(name)
    tall = 1 - (wide & 1)
    if width == height and board != "esp32-s3-lcd-1.28":
        tall = 0
    return board, wide, tall


def _select_board(settings):
    """Publish the selected board and rotation constants.

    Args:
        settings: Board name and rotation indices from _board_settings.
    """
    global BOARD, WIDE, TALL
    board, WIDE, TALL = settings
    if board is None:
        globals().pop("BOARD", None)
    else:
        BOARD = board


_startup = _board_settings(s3lcd.device_info())
_select_board(_startup)


def cd_to_path(path):
    """Switch to the directory containing the running example.

    Args:
        path: Script filename, usually __file__, with Unix or Windows separators.
    """
    path = path.replace("\\", "/")
    if "/" in path:
        os.chdir(path[:path.rfind("/") + 1])


def config(rotation=_DEFAULT, width=320, height=240, options=0, *, device=_DEFAULT,
           scale=_DEFAULT, filter=_DEFAULT, double_buffer=_DEFAULT, zero_copy=_DEFAULT,
           dirty_tracking=_DEFAULT, freq=_DEFAULT, bounce_buffer_lines=_DEFAULT):
    """Construct a desktop display without opening its window.

    Args:
        rotation: Initial quarter turn. RGB displays default to 0 as on hardware.
        double_buffer: framebuffer swap option, ignored by SDL.
        zero_copy: direct drawing option, ignored by SDL.
        dirty_tracking: tile synchronization option, ignored by SDL.
        freq: RGB pixel clock, ignored by SDL.
        bounce_buffer_lines: DMA buffer size, ignored by SDL.
        width: Fallback logical width for nonstandard rotations.
        height: Fallback logical height for nonstandard rotations.
        options: Drawing options passed to the driver.
        scale: Physical multiplier or "pixel" for native virtual LCD pixels.
        filter: Virtual LCD sampling mode (auto, nearest, linear, area).
        device: Profile name, None for LCD only, or omit to inherit S3LCD_DEVICE.

    Returns:
        An uninitialized display.

    Raises:
        ValueError: Unknown device or unsupported device orientation.
        TypeError: RGB options supplied for a different display.
    """
    global _virtual_display
    profile = s3lcd.device_info() if device is _DEFAULT else s3lcd.device_info(device)
    rgb = profile and profile[0] in ("esp32-4848s040c_i", "t-rgb")
    if not rgb and (double_buffer is not _DEFAULT or zero_copy is not _DEFAULT
                        or dirty_tracking is not _DEFAULT or freq is not _DEFAULT
                        or bounce_buffer_lines is not _DEFAULT):
        raise TypeError("RGB panel options require an RGB virtual device")
    if profile:
        name, wide, tall = profile
        settings = _board_settings(profile)
        wide_rotation = settings[1]
        if rotation is _DEFAULT:
            rotation = 0 if rgb else wide_rotation
        width, height = (tall, wide) if wide_rotation & 1 else (wide, tall)
        kwargs = {} if scale is _DEFAULT else {"scale": scale}
        if name == "t-touch-bar":
            kwargs.update(dual_cs=(14, 13), software_rotation=True, dma_rows=160)
        if filter is not _DEFAULT:
            kwargs["filter"] = filter
        if rgb:
            kwargs["bus"] = s3lcd.RGB_BUS()
        display = s3lcd.Display(width, height, rotation=rotation, options=options,
                                device=name, **kwargs)
        _select_board(settings)
        _virtual_display = display
        return _virtual_display

    if filter is not _DEFAULT:
        raise ValueError("filter requires a virtual device")
    if rotation is _DEFAULT:
        rotation = 0

    # A square board can use rotation zero for both orientations.
    _, plain_wide, plain_tall = _startup
    if plain_wide == plain_tall:
        plain_wide = 1
    if rotation == plain_wide:
        width, height = 320, 240
    elif rotation == plain_tall:
        width, height = 240, 320

    return s3lcd.Display(width, height, 1 if scale is _DEFAULT else scale, options=options, device=None)


def deinit(tft, display_off=False):
    """Close the supplied virtual display, retaining legacy LCD-only behavior.

    Args:
        tft: Display returned by config.
        display_off: Accepted for compatibility with physical boards.
    """
    global _virtual_display
    if not s3lcd._is_virtual(tft):
        return
    tft.deinit()
    if tft is _virtual_display:
        _virtual_display = None
        _select_board(_startup)
