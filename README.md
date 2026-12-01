# sqlite-arabic

An FTS5 tokenizer for SQLite that makes Arabic full-text search find the words
people actually type. It is a loadable extension in C99 with no dependencies
beyond the SQLite headers, plus small Python and Go helpers.

```sql
CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic');
INSERT INTO docs(body) VALUES ('ذهب الطالب إلى المدرسة');
SELECT body FROM docs WHERE docs MATCH 'الى المدرسه';
-- ذهب الطالب إلى المدرسة
```

## Contents

- [Why unicode61 is not enough](#why-unicode61-is-not-enough)
- [Install](#install)
- [Quick start](#quick-start)
- [Options](#options)
- [SQL functions](#sql-functions)
- [Query examples](#query-examples)
- [Benchmarks](#benchmarks)
- [Tests](#tests)
- [Security](#security)
- [Limitations](#limitations)
- [Roadmap](#roadmap)
- [Documentation](#documentation)
- [License](#license)

## Why unicode61 is not enough

`unicode61` is SQLite's default FTS5 tokenizer. It works well for many
languages and badly for Arabic, for two reasons.

It treats harakat as separators. They are nonspacing marks, not letters, so
`unicode61` splits a word at each one. «كِتَابٌ» is indexed as «ك», «ت», and
«اب». A search for «كتاب» does not find it, and a fully vocalized text such as
the Quran becomes an index of letter fragments.

It also compares spellings that an Arabic reader treats as the same word as
different strings: «أحمد» and «احمد», «المدرسة» and «المدرسه», «على» and
«علي», «كتـــاب» with tatweel, «١٢٣» and «123», presentation forms pasted out
of a PDF, and Arabic typed on a Persian keyboard.

Each row below is one document and one query. The counts are the number of
matching rows, from `test_unicode61_versus_arabic` in
`python/tests/test_fts.py` (run with `pytest -s` to print the table).

| Document | Query | What differs | unicode61 | arabic |
| --- | --- | --- | ---: | ---: |
| كِتَابٌ | كتاب | harakat (unicode61 splits the word at each mark) | 0 | 1 |
| بِسْمِ ٱللَّهِ | بسم | Quranic tashkeel | 0 | 1 |
| إلى المدرسة | الى المدرسه | hamza under alef, teh marbuta, alef maksura | 0 | 1 |
| أحمد | احمد | hamza on alef | 0 | 1 |
| القرآن | القران | alef with madda | 0 | 1 |
| ٱلرَّحِيمِ | الرحيم | alef wasla (Quranic text) | 0 | 1 |
| على النهر | علي النهر | alef maksura | 0 | 1 |
| كتـــاب | كتاب | tatweel | 0 | 1 |
| ١٢٣ | 123 | Arabic-Indic digits | 0 | 1 |
| ﻻ | لا | lam-alef ligature | 0 | 1 |
| ﺍﻟﻌﺮﺑﻴﺔ | العربية | presentation forms from a PDF | 0 | 1 |
| کتاب | كتاب | Persian kaf | 0 | 1 |
| وMicrosoft | Microsoft | waw attached to a Latin word | 0 | 1 |

The same test file checks that `arabic` still matches what `unicode61`
already matched: «كتاب», «Café» for `cafe`, and «Москва» for `москва`.

On the full Quran text, none of 20 common search words («الله», «الرحمن»,
«الصلاة», ...) finds a single verse with `unicode61`. With `arabic` they find
between 11 and 1664. See [docs/benchmarks.md](docs/benchmarks.md).

## Install

There are no published binaries yet. Tagged releases attach prebuilt
libraries for Linux, macOS, and Windows through
`.github/workflows/release.yml`; until the first tag, build from source.

### Windows

No Visual Studio is needed. The build script uses zig's bundled clang:

```powershell
python -m pip install --user ziglang
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
```

This writes `build\arabic.dll`. `build.ps1` takes these switches:

| Switch | Effect |
| --- | --- |
| `-Test` | build and run the C tests |
| `-Fuzz` | build and run the randomized harness for 5 seconds |
| `-Shell` | download the SQLite 3.54.1 amalgamation, build `build\sqlite3.exe` with FTS5, and build and run the static-link example |
| `-Cross` | cross-compile `arabic.so` (Linux x86_64), `arabic.dylib` (macOS arm64), and a static Linux test binary |

### Linux and macOS

```sh
make            # build/arabic.so or build/arabic.dylib
make test       # C tests
make shell      # build/sqlite3 with FTS5, from the 3.54.1 amalgamation
make static     # build/libarabic.a
```

### CMake

```sh
cmake -S . -B build/cmake
cmake --build build/cmake
ctest --test-dir build/cmake
```

The CMake build has two targets: `arabic` (shared) and `arabic_static`, and
a `test_core` test. On Windows the default generator is Visual Studio, which
is what CI uses. `build.ps1` does not need Visual Studio. MSVC needs `/utf-8`
so the `\u` escapes in the C tests become UTF-8; `CMakeLists.txt` sets it.

### Prebuilt release files

Release files are named by platform, for example `arabic-linux-x86_64.so`.
SQLite derives the entry point name from the file name, which does not work
for those names. Rename the file to `arabic.so` (or `.dll`, `.dylib`), or name
the entry point when loading:

```
.load ./arabic-linux-x86_64.so sqlite3_arabic_init
```

## Quick start

### sqlite3 shell

The `sqlite3` that ships with an operating system often lacks FTS5 or
`.load`. `build.ps1 -Shell` and `make shell` build one that has both.

```sh
./build/sqlite3 :memory: ".read examples/quickstart.sql"
```

On Windows the binary is `.\build\sqlite3.exe`. `examples/quickstart.sql`
contains:

```sql
.load ./build/arabic
SELECT arabic_version();
CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic');
INSERT INTO docs(body) VALUES ('ذهب الطالب إلى المدرسة');
SELECT body FROM docs WHERE docs MATCH 'الى المدرسه';
SELECT arabic_normalize('القرآن');
SELECT token, start, end_offset FROM arabic_tokens('كِتاب');
```

Output:

```
0.1.0
ذهب الطالب إلى المدرسة
القران
كتاب|0|10
```

### Python

The package in `python/` finds the compiled library and loads it. To try it
from a checkout, after building:

```sh
PYTHONPATH=python/src python examples/quickstart.py
```

In PowerShell, set `$env:PYTHONPATH = "python/src"` first. To install it
into an environment with the library inside the package:

```sh
python tools/stage_python_ext.py
python -m pip install ./python
```

```python
import sqlite3
import sqlite_arabic

conn = sqlite_arabic.connect("search.db")   # or sqlite_arabic.load(conn)
conn.execute("CREATE VIRTUAL TABLE IF NOT EXISTS docs USING fts5(body, tokenize = 'arabic')")
conn.execute("INSERT INTO docs(body) VALUES (?)", ("ذهب الطالب إلى المدرسة",))
print(conn.execute("SELECT body FROM docs WHERE docs MATCH ?", ("الى المدرسه",)).fetchall())
```

`load` looks for the library in `SQLITE_ARABIC_PATH`, then next to the
package, then in `build/` at the repository root. If that directory contains
a cross-compiled `arabic.so` next to `arabic.dll`, it opens the one for the
system it is running on. It needs a Python whose
`sqlite3` module allows extension loading. The python.org build for Windows
does. Some builds are compiled without it, and then
`conn.enable_load_extension` does not exist; CI uses Homebrew's Python on
macOS for that reason. `python/pyproject.toml` has a cibuildwheel
configuration for platform wheels.

### Go

`go/sqlitearabic` registers a `database/sql` driver based on
[mattn/go-sqlite3](https://github.com/mattn/go-sqlite3) that loads the
extension on every connection.

```go
db, err := sqlitearabic.Open("search.db")
if err != nil {
	log.Fatal(err)
}
_, err = db.Exec(`CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic')`)
```

go-sqlite3 needs cgo, and it compiles FTS5 only with the `sqlite_fts5` tag:

```sh
cd go
go test -tags sqlite_fts5 ./...
```

On Windows without gcc, zig works as the C compiler:
`$env:CC = "python -m ziglang cc"`. Pure-Go drivers such as
`modernc.org/sqlite` cannot load a C extension. With `CGO_ENABLED=0` the
package still builds, and `Open` returns an error that says so.

### Static linking

To compile the tokenizer into an application instead of loading it, link the
sources in `src/` (or `build/libarabic.a`, or the `arabic_static` CMake
target) and register the entry point before opening a connection:

```c
sqlite3_auto_extension((void (*)(void))sqlite3_arabic_init);
```

SQLite must be compiled with `SQLITE_ENABLE_FTS5`. `examples/static_app.c` is
a complete program; `make static-example` and `build.ps1 -Shell` build and run
it.

## Options

Options follow the tokenizer name as key/value pairs:

```sql
CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic teh 0 stem light');
```

Boolean values accept `0`/`1`, `off`/`on`, `false`/`true`, and `no`/`yes`.
An unknown option or value is an error when the table is created.

| Option | Default | Effect |
| --- | --- | --- |
| `diacritics` | 1 | Remove harakat and tanwin (U+064B to U+065F), superscript alef (U+0670), and the Quranic annotation marks (U+0610 to U+061A and the marks in U+06D6 to U+06ED). The end-of-ayah sign ۝, the rub el hizb ۞, and the sajdah sign ۩ in that range are not marks, so they separate words. |
| `tatweel` | 1 | Remove tatweel (U+0640): «كتـــاب» → «كتاب». |
| `alef` | 1 | Fold أ إ آ ٱ to ا. |
| `teh` | 1 | Fold ة to ه. Set `teh 0` if «مكتبة» and «مكتبه» must stay different. |
| `alef_maksura` | 1 | Fold ى to ي: «على» and «علي» match. |
| `hamza` | 0 | Fold ؤ to و and ئ to ي. Off because «سؤال» and «سوال» are different spellings in careful text. |
| `persian` | 1 | Fold Persian and Urdu lookalikes to the Arabic letters: ی ۍ ې ے ۓ to ي, ک ڪ ګ ڬ to ك, ہ ۂ ھ ۀ ۃ to ه, ں ڻ ڼ to ن. Distinct consonants such as پ چ ژ گ are kept. |
| `digits` | 1 | Map Arabic-Indic (٠ to ٩) and Eastern Arabic-Indic (۰ to ۹) digits to ASCII. |
| `case` | 1 | Lowercase letters in cased scripts (Latin, Greek, Cyrillic, and others). |
| `latin_diacritics` | 1 | Remove accents from Latin letters: «Café» → «cafe». This matches the `unicode61` default. |
| `presentation` | 1 | Map presentation forms (U+FB50 to U+FDFF, U+FE70 to U+FEFF) to base letters, including the ligatures ﻻ → لا and ﷲ → الله. The table is generated from `UnicodeData.txt`. |
| `stem` | `none` | `light` applies the Light10 stemmer after the folds. |

These are ignored inside a word and do not split it: ZWJ, ZWNJ, the Arabic
letter mark (U+061C), the bidi marks (LRM, RLM), the bidi embedding, override,
and isolate controls, the word joiner, and U+FEFF. Arabic
punctuation (، ؛ ؟ « ») separates words, like any other punctuation.

A word also splits where an Arabic letter meets a letter of another script,
so «وMicrosoft» is indexed as «و» and «microsoft». Letters of other scripts
(Hebrew, Cyrillic, CJK, Devanagari, and so on) are kept as tokens.

### Stemming

`stem light` is the Light10 stemmer from Larkey, Ballesteros, and Connell
(SIGIR 2002). It removes a leading «و», one definite article (وال، فال، بال،
كال، لل، ال), and the suffixes ها، ان، ات، ون، ين، يه، ية، ه، ة، ي, with
the minimum lengths from the paper. It never produces an empty token.

It is off by default because it merges words that are not the same. With
`stem light`, «الله» becomes «له», the same stem as «له» ("to him"), and
«على» becomes «عل». «سكان» ("population") becomes «سك», which is also the
stem of «السكة» ("the railway"), so on Arabic Wikipedia that query matches
railway articles as well as population figures.
[docs/design.md](docs/design.md#light10) has the full algorithm and more
examples.

With stemming on, a prefix query matches against the stem and is not stemmed
itself: «المدرسة» is indexed as «مدرس», so `مدرس*` matches it and `المدر*`
does not.

Changing the options of an existing table means creating a new table and
copying the rows into it. FTS5 stores tokens, not the options that produced
them.

## SQL functions

| Function | Returns |
| --- | --- |
| `arabic_normalize(text [, options])` | The text with the folds applied and separators kept. No stemming. Useful for an expression index or a `LIKE` comparison. |
| `arabic_tokens(text [, options])` | A JSON array of `{"token", "start", "end"}`, with byte offsets into `text`. |
| `arabic_tokens(text [, options])` as a table | Rows of `token`, `start`, `end_offset`. |
| `arabic_version()` | `0.1.0` |

```sql
SELECT arabic_normalize('إلى المدرسة');
-- الي المدرسه
SELECT arabic_normalize('إلى المدرسة', 'teh 0 alef_maksura 0');
-- الى المدرسة
SELECT arabic_tokens('كِتاب');
-- [{"token":"كتاب","start":0,"end":10}]
SELECT token, start, end_offset FROM arabic_tokens('قال: «مرحبا»، وMicrosoft');
-- قال|0|6
-- مرحبا|10|20
-- و|25|27
-- microsoft|27|36
SELECT token FROM arabic_tokens('والمدرسون', 'stem light');
-- مدرس
```

The offsets are bytes in the original UTF-8, including any harakat or
tatweel inside the word. «كِتاب» is 10 bytes, and the token covers all of
them.

## Query examples

These are in `examples/queries.sql`. Run them with
`./build/sqlite3 :memory: ".read examples/queries.sql"`.

```sql
.load ./build/arabic
CREATE VIRTUAL TABLE quran USING fts5(body, tokenize = 'arabic');
INSERT INTO quran(body) VALUES
  ('بِسْمِ ٱللَّهِ ٱلرَّحْمَٰنِ ٱلرَّحِيمِ'),
  ('ٱلْحَمْدُ لِلَّهِ رَبِّ ٱلْعَٰلَمِينَ'),
  ('ٱلرَّحْمَٰنِ ٱلرَّحِيمِ');

-- A plain query finds fully vocalized text.
SELECT rowid FROM quran WHERE quran MATCH 'الرحيم';
-- 1
-- 3

-- Phrase.
SELECT rowid FROM quran WHERE quran MATCH '"الرحمن الرحيم"';
-- 1
-- 3

-- NEAR: at most 2 tokens between the two words.
SELECT rowid FROM quran WHERE quran MATCH 'NEAR(بسم الرحيم, 2)';
-- 1

-- Prefix.
SELECT rowid FROM quran WHERE quran MATCH 'الحم*';
-- 2

-- highlight() and snippet() return the stored text, harakat included.
SELECT highlight(quran, 0, '[', ']') FROM quran WHERE quran MATCH 'الرحمن' AND rowid = 1;
-- بِسْمِ ٱللَّهِ [ٱلرَّحْمَٰنِ] ٱلرَّحِيمِ
SELECT snippet(quran, 0, '[', ']', '...', 2) FROM quran WHERE quran MATCH 'رب';
-- ...[رَبِّ] ٱلْعَٰلَمِينَ

-- With stemming, «مدرسة» also finds «المدرسون».
CREATE VIRTUAL TABLE news USING fts5(body, tokenize = 'arabic stem light');
INSERT INTO news(body) VALUES ('يعمل المدرسون في المدرسة');
SELECT count(*) FROM news WHERE news MATCH 'مدرسة';
-- 1
```

## Benchmarks

Indexing the Tanzil Quran text (6,236 verses, 1.29 MB) and 2,000 Arabic
Wikipedia lead sections (0.98 MB) on an AMD Ryzen 5 3500 under Windows 11,
from Python 3.13 with SQLite 3.49.1, second of two runs:

| Corpus | Tokenizer | Index time | MB/s | Index size | ms/query |
| --- | --- | ---: | ---: | ---: | ---: |
| Quran | unicode61 | 0.128 s | 10.08 | 0.56 MB | 0.007 |
| Quran | arabic | 0.116 s | 11.19 | 0.37 MB | 0.020 |
| Quran | arabic stem light | 0.122 s | 10.58 | 0.32 MB | 0.022 |
| Wikipedia | unicode61 | 0.136 s | 7.20 | 0.49 MB | 0.013 |
| Wikipedia | arabic | 0.104 s | 9.40 | 0.48 MB | 0.013 |
| Wikipedia | arabic stem light | 0.125 s | 7.87 | 0.38 MB | 0.018 |

`arabic` was not slower than `unicode61` in these runs. The `unicode61`
queries on the Quran are fast because they match nothing. The machine was
running other builds, and absolute times varied by up to 40 percent between
runs. [docs/benchmarks.md](docs/benchmarks.md) has the method, the corpus
licenses, the per-query match counts, and both runs. To reproduce:

```sh
python bench/bench.py
```

## Tests

| Suite | Command | Covers |
| --- | --- | --- |
| C | `make test` or `build.ps1 -Test` | UTF-8 decoding, each fold, Light10 affixes and length rules, offsets, option parsing (91 checks) |
| Fuzz | `make fuzz` or `build.ps1 -Fuzz` | random and mutated bytes; offsets stay in bounds and ordered, tokens re-normalize to themselves |
| Python | `PYTHONPATH=python/src python -m pytest python/tests` | the extension through SQL: 114 tests on Quranic, news, dialect, mixed-script, PDF, and invalid UTF-8 text; highlight, snippet, prefix, phrase, NEAR |
| Go | `cd go && go test -tags sqlite_fts5 ./...` | loading through go-sqlite3 |
| Tables | `python tools/gen_tables.py --check` | the committed Unicode tables match `UnicodeData.txt` |

CI runs the C and Python tests on Linux, macOS, and Windows, the C tests
under AddressSanitizer and UndefinedBehaviorSanitizer, libFuzzer for 60
seconds, the Go tests, and the table check. It uploads the built library from
each platform.

## Security

The extension reads the text SQLite passes in and writes tokens back. It does
not open files or sockets. Its UTF-8 decoder is bounded by the length FTS5
passes, rejects overlong encodings and surrogates, and treats invalid bytes as
separators instead of reading past them. The fuzz target checks this under
AddressSanitizer.

Loading any SQLite extension lets it run native code in your process. Load
builds you trust, and do not enable extension loading in a process that runs
SQL from untrusted users. See [SECURITY.md](SECURITY.md) for details and for
how to report a vulnerability.

## Limitations

- It folds spelling, not morphology. «كتاب», «كتب», and «كاتب» stay different
  words with or without stemming. There is no root extraction and no handling
  of broken plurals.
- Light10 over-stems some words (see [Stemming](#stemming)).
- Dialect spellings are kept as written. «إيش» and «ايش» match each other,
  but neither matches «ماذا». Letter elongation in chat text («يااااا») is not
  collapsed.
- Quranic Uthmani spelling differs from modern spelling in places. Removing
  the superscript alef turns «ٱلْعَٰلَمِينَ» into «العلمين», which does not
  match the modern «العالمين». The same deletion turns «ٱلْكِتَٰبُ» into
  «الكتب», which does not match «الكتاب».
- The bismillah ligature ﷽ (U+FDFD) has no decomposition in Unicode, so it is
  treated as a symbol, not as words.
- No stopword list. Very common words such as «في» and «من» are indexed.
- The tokenizer registers through the original `fts5_tokenizer` interface and
  ignores the locale argument added in SQLite 3.47.
- Pure-Go SQLite drivers cannot load it.

## Roadmap

Planned:

- Python wheels on PyPI, built with the cibuildwheel configuration in
  `python/pyproject.toml`.
- Linux arm64 and Windows arm64 builds in the release workflow.
- An option to collapse repeated letters in informal text.

Not planned:

- Root-based stemming or full morphological analysis. That is a different
  tool with different trade-offs.
- Stopword removal inside the tokenizer. FTS5 ranks common words low already,
  and stopword lists are application decisions.
- Arabizi (Arabic written in Latin letters and digits, such as «3arabi»).

## Documentation

- [docs/design.md](docs/design.md): Arabic orthography for search, UTF-8
  decoding, how FTS5 calls a tokenizer, offset mapping, the presentation-form
  tables, Light10, and the defaults.
- [docs/benchmarks.md](docs/benchmarks.md): method and full results.
- [include/README.md](include/README.md): the vendored SQLite headers.
- [CONTRIBUTING.md](CONTRIBUTING.md), [CHANGELOG.md](CHANGELOG.md).

## License

MIT. See [LICENSE](LICENSE). The SQLite headers in `include/` are in the
public domain.
