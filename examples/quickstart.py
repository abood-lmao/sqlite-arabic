"""The quick start from the README. Exits non-zero if a check fails."""

import sys

import sqlite_arabic

# A Windows console or pipe may use a code page that has no Arabic letters.
sys.stdout.reconfigure(encoding="utf-8")

conn = sqlite_arabic.connect()
version = conn.execute("SELECT arabic_version()").fetchone()[0]
print("version", version)
assert version == "0.1.0"

conn.execute("CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic')")
conn.execute(
    "INSERT INTO docs(body) VALUES (?)",
    ("ذهب الطالب إلى المدرسة",),
)
rows = conn.execute(
    "SELECT body FROM docs WHERE docs MATCH ?",
    ("الى المدرسه",),
).fetchall()
print("rows", rows)
assert rows == [("ذهب الطالب إلى المدرسة",)]

norm = conn.execute("SELECT arabic_normalize(?)", ("القرآن",)).fetchone()[0]
print("norm", norm)
assert norm == "القران"
print("quickstart ok")
