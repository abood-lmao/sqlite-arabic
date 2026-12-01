#!/usr/bin/env python3
"""Download the SQLite amalgamation into build/sqlite-src.

Only needed for the sqlite3 shell with FTS5 and for the static-link example.
The extension itself compiles against the headers in include/.
"""

from __future__ import annotations

import hashlib
import pathlib
import sys
import urllib.request
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
VERSION = "3540100"
URL = f"https://sqlite.org/2026/sqlite-amalgamation-{VERSION}.zip"
SHA256 = "0a9c8e34352dad46006aa82836d5383bff9dc6bc9ce5a60553c05aa30e6ad1f9"
ZIP = BUILD / "sqlite-amalgamation.zip"
DEST = BUILD / "sqlite-src"


def sha256(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 16), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> int:
    BUILD.mkdir(parents=True, exist_ok=True)
    if not ZIP.exists() or sha256(ZIP) != SHA256:
        print(f"downloading {URL}", file=sys.stderr)
        urllib.request.urlretrieve(URL, ZIP)
    got = sha256(ZIP)
    if got != SHA256:
        print(f"checksum mismatch for {ZIP}: {got}", file=sys.stderr)
        return 1
    with zipfile.ZipFile(ZIP) as z:
        z.extractall(DEST)
    src = DEST / f"sqlite-amalgamation-{VERSION}"
    print(src.relative_to(ROOT).as_posix())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
