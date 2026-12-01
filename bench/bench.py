#!/usr/bin/env python3
"""Compare indexing and query speed of unicode61 and arabic on Arabic text.

Two corpora are downloaded into bench/data on the first run. Neither is
committed. See docs/benchmarks.md for licenses and results.

    python bench/bench.py            # both corpora
    python bench/bench.py --quick    # fewer repeats
"""

from __future__ import annotations

import argparse
import json
import pathlib
import platform
import sqlite3
import statistics
import sys
import time
import urllib.parse
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "python" / "src"))

import sqlite_arabic  # noqa: E402

DATA = ROOT / "bench" / "data"
USER_AGENT = "sqlite-arabic-bench/0.1 (https://github.com/abood-lmao/sqlite-arabic)"

# Tanzil Quran text, "simple" script with full tashkeel. CC BY 3.0; verbatim
# copies only, so the file is read and never modified.
TANZIL_URL = (
    "https://tanzil.net/pub/download/index.php"
    "?quranType=simple&outType=txt-2&agree=true"
)

# Lead sections of Arabic Wikipedia articles, in title order starting at
# WIKI_FROM. CC BY-SA 4.0.
WIKI_API = "https://ar.wikipedia.org/w/api.php"
WIKI_FROM = "ب"
WIKI_PAGES = 2000

TOKENIZERS = [
    ("unicode61", "unicode61"),
    ("arabic", "arabic"),
    ("arabic stem light", "arabic stem light"),
]

# Typed the way a search box is typed: no harakat, hamza often left off.
QUERIES = {
    "quran": ["الله", "الرحمن", "موسى", "عيسى", "الصلاة", "الزكاة", "الجنة", "النار",
              "الكتاب", "الناس", "السماء", "الارض", "يوم", "قال", "الذين", "مؤمن",
              "كفروا", "رسول", "القران", "ابراهيم"],
    "wikipedia": ["مدينة", "الولايات المتحدة", "جامعة", "كرة القدم", "الحرب",
                  "الاردن", "مصر", "تاريخ", "اللغة العربية", "نهر", "الدولة العثمانية",
                  "عاصمة", "سكان", "الفيلم", "مسلسل", "حزب", "الاسلام", "قرية",
                  "اسرائيل", "الرياضة"],
}


def fetch(url: str) -> bytes:
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=60) as resp:
        return resp.read()


def load_quran() -> list[str]:
    path = DATA / "tanzil-simple.txt"
    if not path.exists() or path.stat().st_size < 1000:
        print(f"downloading {TANZIL_URL}", file=sys.stderr)
        path.write_bytes(fetch(TANZIL_URL))
    rows = []
    for line in path.read_text(encoding="utf-8").splitlines():
        parts = line.split("|", 2)
        if len(parts) == 3 and parts[0].isdigit() and parts[2].strip():
            rows.append(parts[2].strip())
    return rows


def load_wikipedia() -> list[str]:
    path = DATA / "arwiki-intros.jsonl"
    if not path.exists():
        print(f"downloading {WIKI_PAGES} article intros from {WIKI_API}", file=sys.stderr)
        params = {
            "action": "query",
            "format": "json",
            "formatversion": "2",
            "generator": "allpages",
            "gapnamespace": "0",
            "gapfilterredir": "nonredirects",
            "gapfrom": WIKI_FROM,
            "gaplimit": "20",
            "prop": "extracts",
            "exintro": "1",
            "explaintext": "1",
            "exlimit": "20",
        }
        out = []
        cont: dict[str, str] = {}
        while len(out) < WIKI_PAGES:
            query = urllib.parse.urlencode({**params, **cont})
            data = json.loads(fetch(f"{WIKI_API}?{query}"))
            for page in data.get("query", {}).get("pages", []):
                text = (page.get("extract") or "").strip()
                if text:
                    out.append({"title": page["title"], "text": text})
            if "continue" not in data:
                break
            cont = {k: v for k, v in data["continue"].items()}
            time.sleep(0.2)
        with path.open("w", encoding="utf-8") as f:
            for row in out[:WIKI_PAGES]:
                f.write(json.dumps(row, ensure_ascii=False) + "\n")
    return [json.loads(line)["text"] for line in path.read_text(encoding="utf-8").splitlines()]


def index_once(conn: sqlite3.Connection, tokenize: str, rows: list[str]) -> float:
    conn.execute("DROP TABLE IF EXISTS t")
    conn.execute(f"CREATE VIRTUAL TABLE t USING fts5(body, tokenize = '{tokenize}')")
    start = time.perf_counter()
    with conn:
        conn.executemany("INSERT INTO t(body) VALUES (?)", ((r,) for r in rows))
    return time.perf_counter() - start


def query_once(conn: sqlite3.Connection, queries: list[str]) -> tuple[float, list[int]]:
    hits = []
    start = time.perf_counter()
    for q in queries:
        hits.append(conn.execute(
            "SELECT count(*) FROM t WHERE t MATCH ?", (q,)
        ).fetchone()[0])
    return time.perf_counter() - start, hits


def run(name: str, rows: list[str], repeats: int) -> dict:
    conn = sqlite_arabic.connect()
    mb = sum(len(r.encode("utf-8")) for r in rows) / 1e6
    queries = [f'"{q}"' for q in QUERIES[name]]
    result = {"corpus": name, "rows": len(rows), "mb": mb, "tokenizers": []}
    for label, tokenize in TOKENIZERS:
        times = [index_once(conn, tokenize, rows) for _ in range(repeats)]
        index_s = statistics.median(times)
        size = conn.execute("SELECT sum(length(block)) FROM t_data").fetchone()[0]
        conn.execute("CREATE VIRTUAL TABLE temp.v USING fts5vocab(main, t, 'row')")
        terms = conn.execute("SELECT count(*) FROM temp.v").fetchone()[0]
        conn.execute("DROP TABLE temp.v")
        q_times = []
        hits: list[int] = []
        for _ in range(repeats * 10):
            t, hits = query_once(conn, queries)
            q_times.append(t)
        q_s = statistics.median(q_times)
        result["tokenizers"].append({
            "tokenizer": label,
            "index_s": index_s,
            "index_mb_s": mb / index_s,
            "index_bytes": size,
            "terms": terms,
            "query_ms": q_s / len(queries) * 1000,
            "hits": dict(zip(QUERIES[name], hits)),
        })
    conn.close()
    return result


def report(results: list[dict]) -> None:
    print(f"python {platform.python_version()}, sqlite {sqlite3.sqlite_version}, "
          f"{platform.system()} {platform.release()} {platform.machine()}")
    for r in results:
        print()
        print(f"{r['corpus']}: {r['rows']} rows, {r['mb']:.2f} MB")
        print("| tokenizer | index time | MB/s | index size | distinct terms | ms/query |")
        print("| --- | ---: | ---: | ---: | ---: | ---: |")
        for t in r["tokenizers"]:
            print(f"| {t['tokenizer']} | {t['index_s']:.3f} s | {t['index_mb_s']:.2f} | "
                  f"{t['index_bytes'] / 1e6:.2f} MB | {t['terms']} | {t['query_ms']:.3f} |")
        print()
        names = [t["tokenizer"] for t in r["tokenizers"]]
        print("| query | " + " | ".join(names) + " |")
        print("| --- |" + " ---: |" * len(names))
        for q in QUERIES[r["corpus"]]:
            print(f"| {q} | " + " | ".join(str(t["hits"][q]) for t in r["tokenizers"]) + " |")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--quick", action="store_true")
    args = parser.parse_args()
    DATA.mkdir(parents=True, exist_ok=True)
    repeats = 1 if args.quick else 5
    results = [
        run("quran", load_quran(), repeats),
        run("wikipedia", load_wikipedia(), repeats),
    ]
    report(results)


if __name__ == "__main__":
    main()
