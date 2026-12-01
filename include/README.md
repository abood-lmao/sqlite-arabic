The files `sqlite3.h` and `sqlite3ext.h` are the public headers from the
SQLite 3.54.1 amalgamation, unmodified.

- Version: 3.54.1 (SQLITE_VERSION_NUMBER 3054001)
- Source: https://sqlite.org/2026/sqlite-amalgamation-3540100.zip
- Source id: 2026-10-16 14:45:20 555e07ef33f69a0957d24d8e555b702464a131d6f1607f4c3c1e4551e8e6ca76

The extension is compiled against these headers and does not link `sqlite3.c`.
At load time it uses the `sqlite3_api_routines` table of whichever SQLite
library loads it. `fts5_tokenizer_v2` was added in SQLite 3.47. The tokenizer
is registered with the legacy `fts5_tokenizer` entry points, which 3.47 and
3.54 still accept and which older libraries only have. Ubuntu 24.04 ships
3.45. Python 3.13 on Windows ships 3.49.
