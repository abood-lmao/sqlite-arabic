"""SQL behavior of the arabic tokenizer. Run from the repository root:

    python -m pytest python/tests
"""

import json
import sqlite3
import sys

import pytest

import sqlite_arabic


@pytest.fixture()
def conn():
    c = sqlite_arabic.connect()
    yield c
    c.close()


def test_native_library_name_comes_first():
    # A cross-compiled build/ directory holds every binary. The loader has to
    # open the one this process can map.
    first = sqlite_arabic._library_names()[0]
    if sys.platform == "win32":
        assert first == "arabic.dll"
    elif sys.platform == "darwin":
        assert first.endswith(".dylib")
    else:
        assert first.endswith(".so")


def test_version(conn):
    assert conn.execute("SELECT arabic_version()").fetchone()[0] == "0.1.0"


def test_normalize_defaults(conn):
    got = conn.execute(
        "SELECT arabic_normalize(?)",
        ("إلى المدرسة",),
    ).fetchone()[0]
    assert got == "الي المدرسه"


def test_normalize_options(conn):
    got = conn.execute(
        "SELECT arabic_normalize(?, 'teh 0 alef_maksura 0')",
        ("إلى",),
    ).fetchone()[0]
    assert got == "الى"


def test_normalize_null(conn):
    assert conn.execute("SELECT arabic_normalize(NULL)").fetchone()[0] is None


def test_bad_option_errors(conn):
    with pytest.raises(sqlite3.OperationalError):
        conn.execute("SELECT arabic_normalize('x', 'stem heavy')")


def test_tokens_json_and_offsets(conn):
    raw = "كِتاب"
    row = conn.execute("SELECT arabic_tokens(?)", (raw,)).fetchone()[0]
    tokens = json.loads(row)
    assert tokens == [{"token": "كتاب", "start": 0, "end": len(raw.encode())}]


def test_tokens_table(conn):
    rows = conn.execute(
        "SELECT token, start, end_offset FROM arabic_tokens(?)",
        ("قال: «مرحبا»، ثم ذهب.",),
    ).fetchall()
    assert [r[0] for r in rows] == ["قال", "مرحبا", "ثم", "ذهب"]


def test_tokens_table_stem(conn):
    rows = conn.execute(
        "SELECT token FROM arabic_tokens(?, 'stem light')",
        ("المدرسة والمدرسون",),
    ).fetchall()
    assert [r[0] for r in rows] == ["مدرس", "مدرس"]


def test_highlight_uses_original_bytes(conn):
    conn.execute("CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic')")
    text = "كِتَابُ العلم"
    conn.execute("INSERT INTO docs(body) VALUES (?)", (text,))
    highlighted = conn.execute(
        "SELECT highlight(docs, 0, '[', ']') FROM docs WHERE docs MATCH 'كتاب'"
    ).fetchone()[0]
    assert highlighted.startswith("[كِتَابُ]")
    assert "العلم" in highlighted


def test_phrase_near_prefix(conn):
    conn.execute("CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic')")
    conn.execute(
        "INSERT INTO docs(body) VALUES (?), (?)",
        (
            "ذهب الطالب إلى المدرسة الكبيرة",
            "الكتاب على الرف",
        ),
    )
    phrase = conn.execute(
        """SELECT body FROM docs WHERE docs MATCH '"الى المدرسه"'"""
    ).fetchall()
    assert len(phrase) == 1
    near = conn.execute(
        "SELECT body FROM docs WHERE docs MATCH 'NEAR(الطالب المدرسه, 5)'"
    ).fetchall()
    assert len(near) == 1
    # Without stemming the indexed token is المدرسه, so the prefix has to be
    # a prefix of that string. مدرس* is not: the token starts with ال.
    prefix = conn.execute(
        "SELECT body FROM docs WHERE docs MATCH 'المدر*'"
    ).fetchall()
    assert len(prefix) == 1
    assert "المدرسة" in prefix[0][0]


def test_stem_light_matches_inflection(conn):
    conn.execute(
        "CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic stem light')"
    )
    conn.execute(
        "INSERT INTO docs(body) VALUES (?)",
        ("يعمل المدرسون في المدرسة",),
    )
    rows = conn.execute(
        "SELECT body FROM docs WHERE docs MATCH 'مدرسة'"
    ).fetchall()
    assert len(rows) == 1
    # The indexed stem is مدرس. A prefix query is not stemmed, so مدرس*
    # matches it and المدر* does not.
    assert conn.execute(
        "SELECT count(*) FROM docs WHERE docs MATCH 'مدرس*'"
    ).fetchone()[0] == 1
    assert conn.execute(
        "SELECT count(*) FROM docs WHERE docs MATCH 'المدر*'"
    ).fetchone()[0] == 0


def test_bad_tokenizer_option(conn):
    with pytest.raises(sqlite3.OperationalError):
        conn.execute(
            "CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic stem heavy')"
        )


def test_invalid_utf8_sql_does_not_crash(conn):
    # SQLite rejects invalid UTF-8 as text. The scalar function still has to
    # accept a blob of arbitrary bytes without crashing.
    blob = b"\xff\xfe\x00\x80\xd8"
    conn.execute("SELECT arabic_normalize(?)", (blob,))
    conn.execute("SELECT arabic_tokens(?)", (blob,))


def test_unicode61_versus_arabic(conn):
    """Cases the default tokenizer misses and arabic matches.

    unicode61 treats a haraka as a separator, so كِتَابٌ is indexed as ك, ت
    and اب. It also does not fold alef variants, teh marbuta, alef maksura,
    tatweel, presentation forms, Persian letters, or Arabic-Indic digits.
    """
    cases = [
        ("كِتَابٌ", "كتاب", "harakat (unicode61 splits the word at each mark)"),
        ("بِسْمِ ٱللَّهِ", "بسم", "Quranic tashkeel"),
        ("إلى المدرسة", "الى المدرسه", "hamza under alef, teh marbuta, alef maksura"),
        ("أحمد", "احمد", "hamza on alef"),
        ("القرآن", "القران", "alef with madda"),
        ("ٱلرَّحِيمِ", "الرحيم", "alef wasla (Quranic text)"),
        ("على النهر", "علي النهر", "alef maksura"),
        ("كتـــاب", "كتاب", "tatweel"),
        ("١٢٣", "123", "Arabic-Indic digits"),
        ("\uFEFB", "لا", "lam-alef ligature"),
        ("\uFE8D\uFEDF\uFECC\uFEAE\uFE91\uFEF4\uFE94", "العربية", "presentation forms from a PDF"),
        ("کتاب", "كتاب", "Persian kaf"),
        ("وMicrosoft", "Microsoft", "waw attached to a Latin word"),
    ]
    conn.execute("CREATE VIRTUAL TABLE uni USING fts5(body, tokenize = 'unicode61')")
    conn.execute("CREATE VIRTUAL TABLE ara USING fts5(body, tokenize = 'arabic')")
    results = []
    for doc, query, what in cases:
        conn.execute("DELETE FROM uni")
        conn.execute("DELETE FROM ara")
        conn.execute("INSERT INTO uni(body) VALUES (?)", (doc,))
        conn.execute("INSERT INTO ara(body) VALUES (?)", (doc,))
        u = conn.execute(
            "SELECT count(*) FROM uni WHERE uni MATCH ?", (query,)
        ).fetchone()[0]
        a = conn.execute(
            "SELECT count(*) FROM ara WHERE ara MATCH ?", (query,)
        ).fetchone()[0]
        results.append((doc, query, what, u, a))
        assert a == 1, (doc, query, u, a)
        assert u == 0, (doc, query, u, a)
    # Printed by pytest -s; this is the table in the README.
    for doc, query, what, u, a in results:
        print(f"| {doc} | {query} | {what} | {u} | {a} |")


def test_unicode61_matches_too(conn):
    """Cases where unicode61 already works, so arabic must not regress them."""
    cases = [
        ("كتاب", "كتاب"),
        ("Café", "cafe"),
        ("Москва", "москва"),
    ]
    conn.execute("CREATE VIRTUAL TABLE uni USING fts5(body, tokenize = 'unicode61')")
    conn.execute("CREATE VIRTUAL TABLE ara USING fts5(body, tokenize = 'arabic')")
    for doc, query in cases:
        conn.execute("DELETE FROM uni")
        conn.execute("DELETE FROM ara")
        conn.execute("INSERT INTO uni(body) VALUES (?)", (doc,))
        conn.execute("INSERT INTO ara(body) VALUES (?)", (doc,))
        for table in ("uni", "ara"):
            n = conn.execute(
                f"SELECT count(*) FROM {table} WHERE {table} MATCH ?", (query,)
            ).fetchone()[0]
            assert n == 1, (table, doc, query)
