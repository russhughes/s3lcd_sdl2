"""Package a desktop MicroPython interpreter with SDL2 demos and s3raycast games."""

import argparse
from pathlib import Path
import platform
import shutil
import tarfile
import tempfile
import zipfile

from generate_devices import generate
from package_vscode import VSIX

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "builds"
GAMES = (
    ("vault", "The Sunless Vault", "-X heapsize=8m desktop/play.py"),
    ("crystal-run", "Crystal Run", "-X heapsize=4m raycast_examples/crystal_run.py --window"),
)


def assemble(folder, args):
    """Copy the runtime, game dependencies, launchers and license notices.

    Args:
        folder: Empty bundle directory in the staging area.
        args: Parsed build paths and target platform.
    """
    windows = args.target == "windows"
    suffix = ".exe" if windows else ""
    shutil.copy2(args.binary, folder / ("micropython" + suffix))
    shutil.copy2(args.debug_binary, folder / ("micropython-debug" + suffix))
    shutil.copy2(VSIX, folder / VSIX.name)
    shutil.copy2(ROOT / "vscode/README.md", folder / "Debugger.md")
    for name in ("demo.py", "START-HERE.txt"):
        shutil.copy2(ROOT / "desktop" / name, folder / name)
    launch = (ROOT / "desktop/launch.json.in").read_text(encoding="utf-8")
    (folder / ".vscode").mkdir()
    (folder / ".vscode/launch.json").write_text(launch.replace("@SUFFIX@", suffix), encoding="utf-8")
    for profile in generate(check=True):
        relative = Path("devices") / profile["id"]
        (folder / relative).mkdir(parents=True)
        for name in ("device.json", profile["background"]):
            shutil.copy2(ROOT / relative / name, folder / relative / name)
    for directory in ("examples", "modules", "lib"):
        shutil.copytree(ROOT / directory, folder / directory,
                        ignore=shutil.ignore_patterns("__pycache__", "*.pyc", ".DS_Store", "*~"))
    # Keep the games' runtime dependencies with the games themselves.
    manifest = args.game / "desktop/package.txt"
    if not manifest.is_file():
        raise SystemExit(f"Missing {manifest}. Use the s3raycast v0.2.0 checkout.")
    entries = manifest.read_text(encoding="utf-8").splitlines()
    for launcher in ("desktop/play.py", "raycast_examples/crystal_run.py"):
        if launcher not in entries:
            raise SystemExit(f"Missing launcher {launcher} in {manifest}")
    for entry in entries:
        path = Path(entry)
        if path.parent not in (Path("desktop"), Path("raycast_examples")):
            raise ValueError(f"Unexpected game path in {manifest}: {entry}")
        (folder / path.parent).mkdir(exist_ok=True)
        shutil.copy2(args.game / path, folder / path)

    licenses = folder / "licenses"
    licenses.mkdir()
    for name, project in (("MicroPython", args.mp), ("s3lcd", ROOT), ("s3raycast", args.game)):
        shutil.copy2(project / "LICENSE", licenses / (name + ".txt"))
    shutil.copy2(args.mp / "lib/micropython-lib/LICENSE", licenses / "micropython-lib.txt")
    shutil.copy2(ROOT / "fonts/truetype/LICENSE_OFL.txt", licenses / "OFL.txt")
    for notice in ("Apache-2.0.txt", "driver.txt", "runtime.txt", "artwork.txt"):
        shutil.copy2(ROOT / "licenses" / notice, licenses / notice)
    if windows:
        shutil.copy2(args.sdl / "bin/SDL2.dll", folder / "SDL2.dll")
        shutil.copy2(args.sdl.parent / "LICENSE.txt", licenses / "SDL2.txt")
        instructions = "Open The Sunless Vault.cmd or Crystal Run.cmd. Keep SDL2.dll beside micropython.exe."
    else:
        shutil.copy2(ROOT / "licenses/SDL2.txt", licenses / "SDL2.txt")
        instructions = "Install the SDL2 runtime and libffi. Run ./vault or ./crystal-run in a terminal."

    interpreter = "micropython.exe" if windows else "./micropython"
    for command, title, options in GAMES:
        if windows:
            script = folder / (title + ".cmd")
            script.write_bytes(('@echo off\r\nsetlocal\r\npushd "%~dp0" || exit /b 1\r\n'
                                f'".\\micropython.exe" {options}\r\n'
                                'if errorlevel 1 pause\r\npopd\r\n').encode("ascii"))
        else:
            script = folder / command
            script.write_text('#!/bin/sh\nset -e\ncd "$(dirname "$0")"\n'
                              f'exec ./micropython {options}\n')
            script.chmod(0o755)

    (folder / "README.txt").write_text(f"""s3lcd_sdl2 v0.6.0 with s3raycast v0.2.0 for {args.target}
Extract the whole folder into a new directory. {instructions}
Use micropython{suffix} for normal runs and micropython-debug{suffix} for debugging.
For VS Code setup and a first breakpoint, open START-HERE.txt.
The desktop interpreter includes s3lcd, s3raycast, framebuf, extended random,
asyncio, select.poll and portable Python utilities. Run help("modules") at
the MicroPython prompt to list the modules available on this platform.

Virtual devices
Keep the devices folder beside both interpreters. List available profiles with
{interpreter} -c "import s3lcd; print(s3lcd.devices())"
Set S3LCD_DEVICE=t-display-s3 in your environment before starting a compatible
program. Unset S3LCD_DEVICE to return to a plain window.
https://russhughes.github.io/s3lcd_sdl2/virtual_devices.html

s3lcd examples
Run these commands from the extracted folder.
{interpreter} -X heapsize=8m examples/hello.py
{interpreter} -X heapsize=8m examples/jpg_tests/jpg_logo.py
Use the window close button to exit a looping demo.
The interpreter includes the fonts in modules/ and the SDL2 helpers in lib/.
To override a frozen module, copy its .py file beside the demo script.
The games use raycast_examples/ and the Vault adapters in desktop/.

The Sunless Vault
Connect your Xbox controller via USB or Bluetooth.
Press A or Enter to play. WASD moves, arrows look, Space attacks, Q guards.
H uses a potion. Esc opens the menu. Tab opens the journal.
Checkpoints use the .s3raycast-vault prefix in your home directory.
After a disconnect or focus loss, release held controls before resuming.

Crystal Run
Press W to walk, A/D to turn, R to replay after winning or Q to quit.

Licenses and credits
Keep the licenses directory with this package. See driver.txt and runtime.txt
there for third-party code, Apache-2.0.txt for PNGenc and Mbed TLS, and
artwork.txt and OFL.txt for artwork and font credits.
""")


def main():
    """Stage a fresh archive and update the runnable files after it succeeds."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=("linux", "windows"))
    parser.add_argument("binary", type=Path)
    parser.add_argument("--debug-binary", type=Path, required=True)
    parser.add_argument("--mp", type=Path, required=True)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--sdl", type=Path)
    args = parser.parse_args()
    windows = args.target == "windows"
    if windows and not args.sdl:
        parser.error("Windows packaging requires --sdl")
    name = "s3lcd-win64" if windows else "s3lcd-linux-" + platform.machine()
    notes = ROOT / "NOTES"
    notes.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=notes, prefix="package-") as work:
        folder = Path(work) / name
        folder.mkdir()
        assemble(folder, args)
        files = sorted(p for p in folder.rglob("*") if p.is_file())
        archive = Path(work) / (name + (".zip" if windows else ".tar.gz"))
        if windows:
            with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as bundle:
                for path in files:
                    bundle.write(path, path.relative_to(work))
        else:
            with tarfile.open(archive, "w:gz") as bundle:
                for path in files:
                    bundle.add(path, arcname=path.relative_to(work))

        # Preserve edits to the retired v0.1.0 adapters outside the runnable tree.
        legacy = OUTPUT / name / "unix"
        if legacy.is_dir() and not legacy.is_symlink():
            retired = [legacy / file for file in ("play.py", "s3pad.py", "tft_config.py")]
            saved = [path for path in retired if path.is_file() and not path.is_symlink()]
            if saved:
                backup = Path(tempfile.mkdtemp(dir=notes, prefix=f"{name}-unix-"))
                print(f"Saving retired adapters in {backup}")
                for path in saved:
                    path.replace(backup / path.name)

        # Replace individual files so running binaries and unrelated files survive.
        for path in files:
            dest = OUTPUT / path.relative_to(work)
            dest.parent.mkdir(parents=True, exist_ok=True)
            path.replace(dest)
        archive.replace(OUTPUT / archive.name)
        print(f"Created builds/{name}/ and builds/{archive.name}")


if __name__ == "__main__":
    main()
