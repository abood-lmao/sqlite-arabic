# Contributing

Bugs, fixes, and small documentation corrections are welcome.

## Build and test

On Windows, from the repository root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Test
$env:PYTHONPATH = "python/src"
python -m pytest python/tests
```

`build.ps1` uses `python -m ziglang cc`. Install it with
`python -m pip install --user ziglang` if the script cannot find it.

On Linux or macOS:

```sh
make test
PYTHONPATH=python/src python -m pytest python/tests
cd go && go test ./...
```

`make test` builds the shared library and the C test. The Python tests need
the library in `build/`. The Go tests need cgo; `TestExtensionPath` does not.

## Unicode tables

`src/arabic_tables.h` is generated. Do not edit it.

```sh
python tools/gen_tables.py
python tools/gen_tables.py --check
```

The script reads `tools/cache/UnicodeData.txt` and downloads Unicode 18.0.0
if that file is missing. The letter ranges in `src/arabic_norm.c` are checked
against the same file. If Unicode adds an Arabic letter, update the ranges in
both places and regenerate.

## Changing the stemmer

Light10 is defined by the prefix list, the suffix list, and the length rules
in `src/arabic_stem.c`. A change that drops a suffix or relaxes a length rule
is a different stemmer. Add a test in `test/test_core.c` with the word and the
stem, and say in `docs/design.md` which step of the algorithm you changed.

## Commit messages

Short, in the imperative, describing the change. Do not add trailers.
