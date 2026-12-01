"""Load the sqlite-arabic FTS5 extension into a sqlite3 connection."""

from __future__ import annotations

import os
import sqlite3
import sys
from pathlib import Path

__version__ = "0.1.0"
ENTRYPOINT = "sqlite3_arabic_init"

_NAMES = (
    "arabic.dll",
    "arabic.so",
    "libarabic.so",
    "arabic.dylib",
    "libarabic.dylib",
)


def find_extension() -> str:
    """Return the path of the compiled extension, or raise FileNotFoundError."""
    env = os.environ.get("SQLITE_ARABIC_PATH")
    if env:
        path = Path(env)
        if path.is_file():
            return str(path)
        raise FileNotFoundError(f"SQLITE_ARABIC_PATH is not a file: {env}")

    here = Path(__file__).resolve().parent
    candidates = [here / name for name in _NAMES]
    for up in range(1, 6):
        try:
            base = here.parents[up]
        except IndexError:
            break
        candidates.extend(base / "build" / name for name in _NAMES)
    for candidate in candidates:
        if candidate.is_file():
            return str(candidate)
    raise FileNotFoundError(
        "arabic extension not found. Build it with build.ps1 or make, "
        "or set SQLITE_ARABIC_PATH."
    )


def load(conn: sqlite3.Connection, path: str | os.PathLike[str] | None = None) -> str:
    """Enable extension loading and load sqlite-arabic. Returns the path used.

    Extension loading stays enabled. It lets this process run native code, so
    only load extensions you trust. See SECURITY.md.
    """
    if path is None:
        chosen = find_extension()
    else:
        chosen = os.fspath(path)
    conn.enable_load_extension(True)
    directory = os.path.dirname(os.path.abspath(chosen))
    if sys.platform == "win32" and directory and hasattr(os, "add_dll_directory"):
        os.add_dll_directory(directory)
    try:
        conn.load_extension(chosen, entrypoint=ENTRYPOINT)
    except TypeError:
        conn.load_extension(chosen)
    return chosen


def connect(database: str | os.PathLike[str] = ":memory:") -> sqlite3.Connection:
    """Open a connection and load the extension."""
    conn = sqlite3.connect(os.fspath(database))
    load(conn)
    return conn
