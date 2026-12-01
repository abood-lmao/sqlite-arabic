"""Table-driven tokenizer tests on real Arabic text.

Every case goes through SQL (arabic_tokens), so these exercise the loaded
extension, not only the C core. Run from the repository root:

    PYTHONPATH=python/src python -m pytest python/tests
"""

from __future__ import annotations

import json
import sqlite3

import pytest

import sqlite_arabic


@pytest.fixture(scope="module")
def conn():
    c = sqlite_arabic.connect()
    yield c
    c.close()


def tokens(conn: sqlite3.Connection, text, options: str | None = None) -> list[str]:
    if options is None:
        row = conn.execute("SELECT arabic_tokens(?)", (text,)).fetchone()
    else:
        row = conn.execute("SELECT arabic_tokens(?, ?)", (text, options)).fetchone()
    return [t["token"] for t in json.loads(row[0])]


# (id, text, options, expected tokens)
CASES = [
    # Quran, Uthmani script from the Tanzil project, full tashkeel.
    ("quran-1:1", "بِسْمِ ٱللَّهِ ٱلرَّحْمَٰنِ ٱلرَّحِيمِ", None,
     ["بسم", "الله", "الرحمن", "الرحيم"]),
    # The superscript alef is a mark and is removed, which gives العلمين.
    # Modern spelling is العالمين. See Limitations in the README.
    ("quran-1:2", "ٱلْحَمْدُ لِلَّهِ رَبِّ ٱلْعَٰلَمِينَ", None,
     ["الحمد", "لله", "رب", "العلمين"]),
    ("quran-2:2 pause marks", "ذَٰلِكَ ٱلْكِتَٰبُ لَا رَيْبَ ۛ فِيهِ ۛ هُدًى لِّلْمُتَّقِينَ", None,
     ["ذلك", "الكتب", "لا", "ريب", "فيه", "هدي", "للمتقين"]),
    ("quran small high sukun U+06E1", "بِسۡمِ ٱللَّهِ", None, ["بسم", "الله"]),
    ("quran maddah and dagger alef", "يَٰٓأَيُّهَا ٱلنَّاسُ", None, ["يايها", "الناس"]),
    ("quran simple-clean", "قل هو الله أحد", None, ["قل", "هو", "الله", "احد"]),
    ("quran end-of-ayah sign", "ٱلرَّحِيمِ ۝ مَٰلِكِ", None, ["الرحيم", "ملك"]),

    # News.
    ("news health",
     "أعلنت وزارة الصحة الأردنية، اليوم الثلاثاء، عن تسجيل ١٢ إصابة جديدة.", None,
     ["اعلنت", "وزاره", "الصحه", "الاردنيه", "اليوم", "الثلاثاء", "عن", "تسجيل", "12",
      "اصابه", "جديده"]),
    ("news oil, Arabic decimal separator",
     "ارتفعت أسعار النفط بنسبة ٣٫٥٪ في تعاملات الأسبوع", None,
     ["ارتفعت", "اسعار", "النفط", "بنسبه", "3", "5", "في", "تعاملات", "الاسبوع"]),
    ("hamza seats kept by default", "سُئل المسؤول عن المرأة", None,
     ["سئل", "المسؤول", "عن", "المراه"]),
    ("hamza 1", "سُئل المسؤول عن المرأة", "hamza 1",
     ["سيل", "المسوول", "عن", "المراه"]),
    ("teh 0 alef_maksura 0", "مكتبة على الطاولة", "teh 0 alef_maksura 0",
     ["مكتبة", "على", "الطاولة"]),
    ("tatweel", "جـــمـيـل جداً", None, ["جميل", "جدا"]),

    # Mixed Arabic and English.
    ("mixed versions", "يدعم SQLite البحث النصي عبر FTS5 منذ الإصدار 3.9.0", None,
     ["يدعم", "sqlite", "البحث", "النصي", "عبر", "fts5", "منذ", "الاصدار", "3", "9", "0"]),
    ("mixed waw before Latin", "قال المدير: «نعمل مع Google وMicrosoft».", None,
     ["قال", "المدير", "نعمل", "مع", "google", "و", "microsoft"]),
    ("mixed lam tatweel Latin", "تحديث جديد لـAPI الخرائط", None,
     ["تحديث", "جديد", "ل", "api", "الخرائط"]),
    ("mixed shadda", "حمّل التطبيق من App Store أو Google Play", None,
     ["حمل", "التطبيق", "من", "app", "store", "او", "google", "play"]),
    ("Latin accents", "Café ومقهى", None, ["cafe", "ومقهي"]),
    ("Latin accents kept", "Café ومقهى", "latin_diacritics 0", ["café", "ومقهي"]),

    # Dialects. Spellings stay as written; only orthography is folded.
    ("levantine", "شو بدك تعمل هلق؟", None, ["شو", "بدك", "تعمل", "هلق"]),
    ("egyptian", "إزيك؟ عامل إيه النهارده", None, ["ازيك", "عامل", "ايه", "النهارده"]),
    ("gulf", "وش تبي؟ أبي أروح البيت", None, ["وش", "تبي", "ابي", "اروح", "البيت"]),
    ("maghrebi", "واش راك؟ لاباس", None, ["واش", "راك", "لاباس"]),
    ("chat elongation is not collapsed", "يااااا سلااام", None, ["يااااا", "سلااام"]),
    ("informal teh marbuta", "مدرسه مدرسة", None, ["مدرسه", "مدرسه"]),

    # Presentation forms, as text copied out of PDFs.
    ("pdf العربية",
     "\uFE8D\uFEDF\uFECC\uFEAE\uFE91\uFEF4\uFE94", None, ["العربيه"]),
    ("pdf محمد", "\uFEE3\uFEA4\uFEE4\uFEAA", None, ["محمد"]),
    ("pdf بسم and Allah ligature", "\uFE91\uFEB4\uFEE2 \uFDF2", None, ["بسم", "الله"]),
    ("lam-alef ligature", "\uFEFB", None, ["لا"]),
    # U+FDFD has no Unicode decomposition, so it is not the bismillah words.
    ("bismillah ligature stays a symbol", "\uFDFD", None, []),
    ("lam-alef-hamza ligature", "\uFEF7", None, ["لا"]),
    ("lam-alef-hamza alef 0", "\uFEF7", "alef 0", ["لأ"]),
    ("presentation fatha medial is a mark", "\uFEE3\uFEA4\uFEE4\uFEAA\uFE77", None, ["محمد"]),
    ("presentation 0", "\uFEFB", "presentation 0", ["\uFEFB"]),

    # Persian and Urdu.
    ("persian zwnj", "کتاب\u200cهای فارسی", None, ["كتابهاي", "فارسي"]),
    ("persian 0", "کتاب", "persian 0", ["کتاب"]),
    ("urdu", "یہ کتاب ہے", None, ["يه", "كتاب", "هي"]),

    # Digits.
    ("digits", "عام ٢٠٢٦ و ۱۴۰۵", None, ["عام", "2026", "و", "1405"]),
    ("digits 0", "٢٠٢٦", "digits 0", ["٢٠٢٦"]),

    # Format and bidi controls.
    ("rle pdf", "\u202Bمرحبا\u202C بالعالم", None, ["مرحبا", "بالعالم"]),
    ("rlm lrm", "\u200Fشكرا\u200E", None, ["شكرا"]),
    ("zwj inside word", "كـ\u200dتاب", None, ["كتاب"]),
    ("arabic letter mark", "كت\u061cاب", None, ["كتاب"]),
    ("bom", "\ufeffنص", None, ["نص"]),

    # Arabic punctuation separates.
    ("punctuation", "مرحبا؛وداعا،أهلا؟نعم", None, ["مرحبا", "وداعا", "اهلا", "نعم"]),

    # Other scripts are indexed too.
    ("cyrillic hebrew", "Привет, мир — שלום עולם", None, ["привет", "мир", "שלום", "עולם"]),
    ("cjk", "中文 搜索", None, ["中文", "搜索"]),

    # Light10, one case per affix in the published lists.
    ("stem waw", "وكتب", "stem light", ["كتب"]),
    ("stem wal", "والكتاب", "stem light", ["كتاب"]),
    ("stem fal", "فالكتاب", "stem light", ["كتاب"]),
    ("stem bal", "بالقلم", "stem light", ["قلم"]),
    ("stem kal", "كالبحر", "stem light", ["بحر"]),
    ("stem ll", "للطالب", "stem light", ["طالب"]),
    ("stem al", "الطالب", "stem light", ["طالب"]),
    ("stem ha", "كتابها", "stem light", ["كتاب"]),
    ("stem an", "كتابان", "stem light", ["كتاب"]),
    ("stem at", "مكتبات", "stem light", ["مكتب"]),
    ("stem wn", "معلمون", "stem light", ["معلم"]),
    ("stem yn", "معلمين", "stem light", ["معلم"]),
    ("stem yh", "عربيه", "stem light", ["عرب"]),
    ("stem yp (teh 0)", "عربية", "stem light teh 0", ["عرب"]),
    ("stem h", "كتابه", "stem light", ["كتاب"]),
    ("stem p (teh 0)", "مدرسة", "stem light teh 0", ["مدرس"]),
    ("stem y", "كتابي", "stem light", ["كتاب"]),
    ("stem two suffixes", "سياراتها", "stem light", ["سيار"]),
    ("stem waw kept on 3 letters", "ولد", "stem light", ["ولد"]),
    ("stem article kept when 1 would remain", "ال", "stem light", ["ال"]),
    ("stem with tashkeel", "وَالْكِتَابُ", "stem light", ["كتاب"]),
    ("stem waw and article", "والدين", "stem light", ["دين"]),
    ("overstem على", "على", "stem light", ["عل"]),
    ("overstem الله", "الله", "stem light", ["له"]),
    ("stem leaves Latin alone", "Teachers المعلمون", "stem light", ["teachers", "معلم"]),
]


@pytest.mark.parametrize("name,text,options,want", CASES, ids=[c[0] for c in CASES])
def test_tokens(conn, name, text, options, want):
    assert tokens(conn, text, options) == want


INVALID = [
    ("stray byte splits", b"\xd9\x83\xd8\xaa\xff\xd8\xa7\xd8\xa8", ["كت", "اب"]),
    ("truncated at end", b"\xd9\x83\xd8", ["ك"]),
    ("overlong slash and surrogate", b"\xc0\xaf\xed\xa0\x80", []),
    ("overlong three-byte", b"\xe0\x80\xaf", []),
    ("above U+10FFFF", b"\xf4\x90\x80\x80abc", ["abc"]),
    ("lone continuation bytes", b"\x80\x80\xd9\x83", ["ك"]),
]


@pytest.mark.parametrize("name,blob,want", INVALID, ids=[c[0] for c in INVALID])
def test_invalid_utf8(conn, name, blob, want):
    assert tokens(conn, blob) == want


def test_offsets_round_trip_over_corpus(conn):
    """For every token, normalizing the original slice gives the token."""
    for name, text, options, _ in CASES:
        if options and "stem" in options:
            continue
        raw = text.encode("utf-8")
        if options is None:
            rows = conn.execute("SELECT arabic_tokens(?)", (text,)).fetchone()[0]
        else:
            rows = conn.execute("SELECT arabic_tokens(?, ?)", (text, options)).fetchone()[0]
        for t in json.loads(rows):
            piece = raw[t["start"]:t["end"]].decode("utf-8")
            if options is None:
                norm = conn.execute("SELECT arabic_normalize(?)", (piece,)).fetchone()[0]
            else:
                norm = conn.execute(
                    "SELECT arabic_normalize(?, ?)", (piece, options)
                ).fetchone()[0]
            assert norm == t["token"], (name, piece, t)


@pytest.fixture()
def docs(conn):
    conn.execute("DROP TABLE IF EXISTS docs")
    conn.execute("CREATE VIRTUAL TABLE docs USING fts5(title, body, tokenize = 'arabic')")
    rows = [
        ("الفاتحة", "بِسْمِ ٱللَّهِ ٱلرَّحْمَٰنِ ٱلرَّحِيمِ"),
        ("خبر", "أعلنت وزارة الصحة الأردنية، اليوم الثلاثاء، عن تسجيل ١٢ إصابة جديدة."),
        ("pdf", "\uFE8D\uFEDF\uFECC\uFEAE\uFE91\uFEF4\uFE94 \uFEFB"),
        ("tech", "قال المدير: «نعمل مع Google وMicrosoft». عام ٢٠٢٦"),
        ("zwj", "كـ\u200dتاب جديد"),
    ]
    conn.executemany("INSERT INTO docs(title, body) VALUES (?, ?)", rows)
    yield conn
    conn.execute("DROP TABLE docs")


def match(conn, q: str) -> list[str]:
    return [r[0] for r in conn.execute(
        "SELECT title FROM docs WHERE docs MATCH ? ORDER BY rowid", (q,)
    )]


QUERIES = [
    ("vocalized query", "كِتَابٌ", ["zwj"]),
    ("hamza-less query", "اعلنت", ["خبر"]),
    ("teh marbuta query", "وزارة", ["خبر"]),
    ("ligature query", "\uFEFB", ["pdf"]),
    ("plain query on pdf text", "العربية", ["pdf"]),
    ("prefix on pdf text", "العرب*", ["pdf"]),
    ("ascii digits find Arabic-Indic", "2026", ["tech"]),
    ("Latin after waw", "microsoft", ["tech"]),
    ("phrase", '"الرحمن الرحيم"', ["الفاتحة"]),
    ("phrase out of order", '"الرحيم الرحمن"', []),
    ("NEAR 2", "NEAR(بسم الرحيم, 2)", ["الفاتحة"]),
    ("NEAR 1", "NEAR(بسم الرحيم, 1)", []),
    ("column filter", "title : الفاتحه", ["الفاتحة"]),
    ("AND", "الصحه AND الاردنيه", ["خبر"]),
    ("NOT", "الله NOT الرحيم", []),
    ("prefix with tashkeel in query", "إصاب*", ["خبر"]),
]


@pytest.mark.parametrize("name,q,want", QUERIES, ids=[c[0] for c in QUERIES])
def test_queries(docs, name, q, want):
    assert match(docs, q) == want


def test_indexed_terms(docs):
    docs.execute("CREATE VIRTUAL TABLE temp.v USING fts5vocab(main, docs, 'row')")
    terms = {r[0] for r in docs.execute("SELECT term FROM temp.v")}
    docs.execute("DROP TABLE temp.v")
    for t in ("بسم", "الله", "الرحمن", "العربيه", "لا", "microsoft", "2026", "كتاب"):
        assert t in terms
    for t in ("ٱللَّهِ", "وmicrosoft", "\uFEFB", "٢٠٢٦"):
        assert t not in terms


def test_highlight_returns_original_bytes(docs):
    def hl(q):
        return docs.execute(
            "SELECT highlight(docs, 1, '[', ']') FROM docs WHERE docs MATCH ?", (q,)
        ).fetchone()[0]

    assert hl("الرحمن") == "بِسْمِ ٱللَّهِ [ٱلرَّحْمَٰنِ] ٱلرَّحِيمِ"
    assert hl("العربيه") == "[\uFE8D\uFEDF\uFECC\uFEAE\uFE91\uFEF4\uFE94] \uFEFB"
    assert hl("microsoft") == "قال المدير: «نعمل مع Google و[Microsoft]». عام ٢٠٢٦"
    assert hl("كتاب") == "[كـ\u200dتاب] جديد"
    assert hl("2026") == "قال المدير: «نعمل مع Google وMicrosoft». عام [٢٠٢٦]"


def test_snippet_keeps_tashkeel(docs):
    got = docs.execute(
        "SELECT snippet(docs, 1, '[', ']', '...', 2) FROM docs WHERE docs MATCH 'الرحيم'"
    ).fetchone()[0]
    assert got == "...ٱلرَّحْمَٰنِ [ٱلرَّحِيمِ]"
