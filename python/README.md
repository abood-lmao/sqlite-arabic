# sqlite-arabic for Python

`sqlite_arabic.load(conn)` enables SQLite extension loading and loads
`arabic.dll`, `arabic.so`, or `arabic.dylib`.

The build looks in `SQLITE_ARABIC_PATH`, next to this package (so a wheel can
carry the compiled extension), and in `build/` at the repository root. If
`build/` contains more than one binary, the one for this operating system is
used.

```python
import sqlite3
import sqlite_arabic

conn = sqlite_arabic.connect()
conn.execute("CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic')")
```

The C extension is the product. See the repository README for the tokenizer
options, SQL functions, and the Go helper.
