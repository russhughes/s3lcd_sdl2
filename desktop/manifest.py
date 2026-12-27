"""Freeze the shared SDL helpers and portable MicroPython libraries."""
include("../manifest.py")
include("$(MPY_DIR)/extmod/asyncio")

for library in (
    "abc", "argparse", "base64", "bisect", "cbor2", "collections-defaultdict",
    "colorsys", "contextlib", "copy", "datetime", "fnmatch", "functools", "gzip",
    "html", "inspect", "itertools", "keyword", "logging", "operator", "pathlib",
    "pprint", "shutil", "stat", "string", "struct", "tarfile-write", "tempfile",
    "traceback", "unittest", "uuid", "zlib",
):
    require(library)
