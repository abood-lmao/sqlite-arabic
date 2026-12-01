#!/usr/bin/env python3
"""Copy the extension built for this platform into the Python package directory."""

import pathlib
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
DEST = ROOT / "python" / "src" / "sqlite_arabic"


def native_name() -> str:
    if sys.platform == "win32":
        return "arabic.dll"
    if sys.platform == "darwin":
        return "arabic.dylib"
    return "arabic.so"


def main() -> int:
    name = native_name()
    src = BUILD / name
    if not src.is_file():
        print(f"{src} not found; build the extension first", file=sys.stderr)
        return 1
    DEST.mkdir(parents=True, exist_ok=True)
    for stale in ("arabic.dll", "arabic.so", "arabic.dylib"):
        if stale != name and (DEST / stale).exists():
            (DEST / stale).unlink()
    shutil.copy2(src, DEST / name)
    print(f"copied {name} to {DEST.relative_to(ROOT).as_posix()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
