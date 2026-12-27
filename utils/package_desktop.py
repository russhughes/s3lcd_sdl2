"""Package a desktop MicroPython interpreter with SDL2 demos and s3raycast games."""

import argparse
from pathlib import Path
import platform
import shutil
import tarfile
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "builds"
EXAMPLES = (
    "__init__.py", "crystal_run.py", "guition.py", "rpg.py", "dungeon.py",
    "quest.py", "player.py", "caves.bin", "stone.bin", "vault.py", "vaultart.py",
    "vaultbuttons.py", "vaultkeys.py", "vaultsmall.py", "vaultworld.py",
)
GAMES = (
    ("vault", "The Sunless Vault", "-X heapsize=8m unix/play.py"),
    ("crystal-run", "Crystal Run", "-X heapsize=4m raycast_examples/crystal_run.py --window"),
)


def assemble(folder, args):
    """Copy the runtime, game dependencies, launchers and license notices.

    Args:
        folder: Empty bundle directory in the staging area.
        args: Parsed build paths and target platform.
    """
    windows = args.target == "windows"
    shutil.copy2(args.binary, folder / args.binary.name)
    for directory in ("examples", "modules", "lib"):
        shutil.copytree(ROOT / directory, folder / directory,
                        ignore=shutil.ignore_patterns("__pycache__", "*.pyc", ".DS_Store", "*~"))
    for subdir, names in (("raycast_examples", EXAMPLES), ("unix", ("play.py", "s3pad.py", "tft_config.py"))):
        (folder / subdir).mkdir()
        for name in names:
            shutil.copy2(args.game / subdir / name, folder / subdir / name)

    licenses = folder / "licenses"
    licenses.mkdir()
    for name, project in (("MicroPython", args.mp), ("s3lcd", ROOT), ("s3raycast", args.game)):
        shutil.copy2(project / "LICENSE", licenses / (name + ".txt"))
    shutil.copy2(args.mp / "lib/micropython-lib/LICENSE", licenses / "micropython-lib.txt")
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

    (folder / "README.txt").write_text(f"""s3lcd_sdl2 with s3raycast for {args.target}
Extract the whole folder. {instructions}
The desktop interpreter includes s3lcd, s3raycast, framebuf, extended random,
asyncio, select.poll and portable Python utilities. Run help("modules") at
the MicroPython prompt to list the modules available on this platform.

s3lcd examples
Run these commands from the extracted folder.
{interpreter} -X heapsize=8m examples/hello.py
{interpreter} -X heapsize=8m examples/jpg_tests/jpg_logo.py
Use the window close button to exit a looping demo.
The interpreter includes the fonts in modules/ and the SDL2 helpers in lib/.
To override a frozen module, copy its .py file beside the demo script.
The two games use raycast_examples/ and their own launchers.

The Sunless Vault
Connect your Xbox controller via USB or Bluetooth.
Press A or Enter to play. WASD moves, arrows look, Space attacks, Q guards.
H uses a potion. Esc opens the menu. Tab opens the journal.
Checkpoints use the .s3raycast-vault prefix in your home directory.

Crystal Run
Press W to walk, A/D to turn, R to replay after winning or Q to quit.

Kenney Tiny Dungeon and Input Prompts artwork is CC0. See licenses.
""")


def main():
    """Stage a fresh archive and update the runnable files after it succeeds."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=("linux", "windows"))
    parser.add_argument("binary", type=Path)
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

        # Replace individual files so running binaries and unrelated files survive.
        for path in files:
            dest = OUTPUT / path.relative_to(work)
            dest.parent.mkdir(parents=True, exist_ok=True)
            path.replace(dest)
        archive.replace(OUTPUT / archive.name)
        print(f"Created builds/{name}/ and builds/{archive.name}")


if __name__ == "__main__":
    main()
