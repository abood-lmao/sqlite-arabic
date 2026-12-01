#!/usr/bin/env python3
"""Generate src/arabic_tables.h from UnicodeData.txt.

The tables are the Arabic presentation-form decompositions and the Latin
case/diacritic folds. Everything else in the normalizer (tashkeel ranges,
alef folding, Light10) is written out in the C sources so it can be read
without regenerating it.

UnicodeData.txt is not committed. By default this reads tools/cache/UnicodeData.txt
and, if that file is missing, downloads Unicode 18.0.0.
"""

from __future__ import annotations

import argparse
import pathlib
import sys
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parents[1]
CACHE = ROOT / "tools" / "cache" / "UnicodeData.txt"
OUT = ROOT / "src" / "arabic_tables.h"
UNICODE_VERSION = "18.0.0"
UNICODE_URL = (
    "https://www.unicode.org/Public/18.0.0/ucd/UnicodeData.txt"
)

# Keep this in sync with arabic_is_arabic_letter() in src/arabic_norm.c.
# Category-L code points intentionally left out are tatweel and Quranic
# small letters; those are classified as tatweel or marks, not letters.
ARABIC_LETTER_RANGES = [
    (0x0620, 0x063F),
    (0x0641, 0x064A),
    (0x066E, 0x066F),
    (0x0671, 0x06D3),
    (0x06D5, 0x06D5),
    (0x06EE, 0x06EF),
    (0x06FA, 0x06FC),
    (0x06FF, 0x06FF),
    (0x0750, 0x077F),
    (0x0870, 0x0882),
    (0x0886, 0x0886),
    (0x0889, 0x088D),
    (0x088F, 0x088F),
    (0x08A0, 0x08C8),
    (0x10EC2, 0x10EC4),
    (0x10EC6, 0x10EC7),
    (0x10ED9, 0x10EEE),
]

# Letters by category that the tokenizer must NOT treat as word characters.
NOT_LETTERS = {
    0x0640,  # TATWEEL
    0x06E5,  # SMALL WAW
    0x06E6,  # SMALL YEH
    0x0883,  # TATWEEL WITH OVERSTRUCK HAMZA
    0x0884,  # TATWEEL WITH OVERSTRUCK WAW
    0x0885,  # TATWEEL WITH TWO DOTS BELOW
    0x0887,  # BASELINE ROUND DOT
    0x088E,  # VERTICAL TAIL
    0x08C9,  # SMALL FARSI YEH
    0x10EC5,  # SMALL YEH BARREE WITH TWO DOTS BELOW
}

LATIN_BLOCKS = [
    (0x00C0, 0x024F),
    (0x1E00, 0x1EFF),
    (0x2C60, 0x2C7F),
    (0xA720, 0xA7FF),
    (0xAB30, 0xAB6F),
]

PRES_BLOCKS = [
    (0xFB50, 0xFDFF),
    (0xFE70, 0xFEFE),  # FEFF is BOM / ZWNBSP, not a presentation form
]


def in_ranges(cp: int, ranges) -> bool:
    return any(a <= cp <= b for a, b in ranges)


def load_records(path: pathlib.Path) -> dict[int, dict]:
    records = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        parts = line.split(";")
        if len(parts) < 15:
            continue
        cp = int(parts[0], 16)
        records[cp] = {
            "name": parts[1],
            "cat": parts[2],
            "decomp": parts[5],
            "lower": parts[13],
        }
    return records


def decomp_cps(field: str, compatibility: bool) -> list[int]:
    """Return decomposition code points.

    compatibility=False keeps only canonical mappings (no <tag>).
    compatibility=True keeps mappings that have a tag, which is how
    Arabic presentation forms are stored.
    """
    if not field:
        return []
    has_tag = "<" in field
    if has_tag and not compatibility:
        return []
    if not has_tag and compatibility:
        # Canonical mappings are not presentation-form expansions.
        return []
    out = []
    for tok in field.split():
        if tok.startswith("<"):
            continue
        out.append(int(tok, 16))
    return out


def simple_lower(cp: int, records: dict[int, dict]) -> int:
    rec = records.get(cp)
    if rec and rec["lower"]:
        return int(rec["lower"], 16)
    return cp


def latin_base(cp: int, records: dict[int, dict], depth: int = 0) -> int:
    """Unaccented lowercase base, using canonical decomposition only."""
    if depth > 4:
        return simple_lower(cp, records)
    rec = records.get(cp)
    if not rec:
        return cp
    parts = decomp_cps(rec["decomp"], compatibility=False)
    for d in parts:
        cat = records.get(d, {}).get("cat", "")
        if cat.startswith("L"):
            return latin_base(simple_lower(d, records), records, depth + 1)
    return simple_lower(cp, records)


def expand_pres(cps: list[int], records: dict[int, dict], depth: int = 0) -> list[int]:
    if depth > 4:
        return cps
    out = []
    changed = False
    for cp in cps:
        rec = records.get(cp)
        inner = decomp_cps(rec["decomp"], compatibility=True) if rec else []
        if inner:
            out.extend(expand_pres(inner, records, depth + 1))
            changed = True
        else:
            out.append(cp)
    return out if changed else cps


def is_token_cp(cp: int, records: dict[int, dict]) -> bool:
    cat = records.get(cp, {}).get("cat", "")
    if cat.startswith("L"):
        return True
    if cat == "Nd":
        return True
    return False


def generate(records: dict[int, dict]) -> str:
    pres_rows = []
    for cp, rec in sorted(records.items()):
        if not in_ranges(cp, PRES_BLOCKS):
            continue
        raw = decomp_cps(rec["decomp"], compatibility=True)
        if not raw:
            continue
        expanded = expand_pres(raw, records)
        if not expanded or len(expanded) > 18:
            # The bismillah ligature has no decomposition. Anything longer
            # than a short ligature is rejected so a bad Unicode line cannot
            # blow the fixed out[] array. 18 covers Allah and lam-alef.
            raise SystemExit(f"decomposition of U+{cp:04X} has {len(expanded)} cps")
        token = 1 if any(is_token_cp(c, records) for c in expanded) else 0
        pres_rows.append((cp, token, expanded))

    # Sanity checks against Unicode 18. These fail the build if the parser drifts.
    by_cp = {cp: (token, exp) for cp, token, exp in pres_rows}
    expect = {
        0xFEFB: [0x0644, 0x0627],
        0xFEF5: [0x0644, 0x0622],
        0xFDF2: [0x0627, 0x0644, 0x0644, 0x0647],
        0xFB50: [0x0671],
    }
    for cp, want in expect.items():
        got = by_cp.get(cp)
        if got is None or got[1] != want:
            raise SystemExit(f"U+{cp:04X} decomposed to {got}, want {want}")

    latin_rows = []
    for cp, rec in sorted(records.items()):
        if not in_ranges(cp, LATIN_BLOCKS):
            continue
        if not rec["cat"].startswith("L"):
            continue
        lower = simple_lower(cp, records)
        base = latin_base(cp, records)
        latin_rows.append((cp, lower, base))

    latin_by = {cp: (lower, base) for cp, lower, base in latin_rows}
    latin_expect = {
        0x00C9: (0x00E9, 0x0065),  # É
        0x00E9: (0x00E9, 0x0065),  # é
        0x00D1: (0x00F1, 0x006E),  # Ñ
        0x00E7: (0x00E7, 0x0063),  # ç
    }
    for cp, want in latin_expect.items():
        if latin_by.get(cp) != want:
            raise SystemExit(f"Latin U+{cp:04X} -> {latin_by.get(cp)}, want {want}")

    max_out = max(len(exp) for _, _, exp in pres_rows)
    lines = []
    a = lines.append
    a("/* Generated by tools/gen_tables.py. Do not edit.")
    a(f"   Source: Unicode {UNICODE_VERSION} UnicodeData.txt")
    a(f"   {UNICODE_URL}")
    a("   Regenerate: python tools/gen_tables.py")
    a("*/")
    a("#ifndef ARABIC_TABLES_H")
    a("#define ARABIC_TABLES_H")
    a("")
    a("#include <stdint.h>")
    a("")
    a(f"#define ARABIC_PRES_MAX {max_out}")
    a("typedef struct ArabicPres {")
    a("  uint32_t cp;")
    a("  uint8_t n;")
    a("  uint8_t token; /* 1 if the expansion contains a letter or digit */")
    a("  uint32_t out[ARABIC_PRES_MAX];")
    a("} ArabicPres;")
    a("")
    a("static const ArabicPres arabic_pres[] = {")
    for cp, token, exp in pres_rows:
        cells = ", ".join(f"0x{c:04X}" for c in exp)
        pad = ", ".join(["0"] * (max_out - len(exp)))
        inside = cells if not pad else cells + ", " + pad
        a(f"  {{0x{cp:04X}, {len(exp)}, {token}, {{{inside}}}}},")
    a("};")
    a(f"#define ARABIC_PRES_COUNT {len(pres_rows)}")
    a("")
    a("typedef struct ArabicLatin {")
    a("  uint32_t cp;")
    a("  uint32_t lower; /* simple lowercase, accent kept */")
    a("  uint32_t base;  /* lowercase letter with canonical marks removed */")
    a("} ArabicLatin;")
    a("")
    a("static const ArabicLatin arabic_latin[] = {")
    for cp, lower, base in latin_rows:
        a(f"  {{0x{cp:04X}, 0x{lower:04X}, 0x{base:04X}}},")
    a("};")
    a(f"#define ARABIC_LATIN_COUNT {len(latin_rows)}")
    a("")
    a("#endif")
    a("")
    return "\n".join(lines), pres_rows, latin_rows


def audit(records: dict[int, dict]) -> None:
    """Fail if the C letter ranges drift from UnicodeData."""
    missed = []
    extra = []
    blocks = [
        (0x0600, 0x06FF),
        (0x0750, 0x077F),
        (0x0870, 0x089F),
        (0x08A0, 0x08FF),
        (0x10EC0, 0x10EFF),
    ]
    for cp, rec in sorted(records.items()):
        if not in_ranges(cp, blocks):
            continue
        is_letter = rec["cat"].startswith("L")
        covered = in_ranges(cp, ARABIC_LETTER_RANGES)
        if is_letter and not covered and cp not in NOT_LETTERS:
            missed.append((cp, rec["cat"], rec["name"]))
        if covered and not is_letter:
            extra.append((cp, rec["cat"], rec["name"]))
        if cp in NOT_LETTERS and covered:
            extra.append((cp, rec["cat"], rec["name"] + " (listed as not-a-letter)"))
    if missed or extra:
        for cp, cat, name in missed:
            print(f"MISS U+{cp:04X} {cat} {name}", file=sys.stderr)
        for cp, cat, name in extra:
            print(f"EXTRA U+{cp:04X} {cat} {name}", file=sys.stderr)
        raise SystemExit("Arabic letter ranges do not match UnicodeData.txt")
    print("arabic letter ranges match UnicodeData.txt", file=sys.stderr)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--unicode", type=pathlib.Path, default=CACHE)
    parser.add_argument("--out", type=pathlib.Path, default=OUT)
    parser.add_argument("--check", action="store_true",
                        help="exit 1 if --out differs from a fresh generation")
    args = parser.parse_args()
    if not args.unicode.exists():
        args.unicode.parent.mkdir(parents=True, exist_ok=True)
        print(f"downloading {UNICODE_URL}", file=sys.stderr)
        urllib.request.urlretrieve(UNICODE_URL, args.unicode)
    records = load_records(args.unicode)
    text, pres_rows, latin_rows = generate(records)
    audit(records)
    print(
        f"presentation forms: {len(pres_rows)}, latin letters: {len(latin_rows)}",
        file=sys.stderr,
    )
    if args.check:
        current = args.out.read_text(encoding="utf-8") if args.out.exists() else ""
        if current != text:
            print(f"{args.out} is out of date; run python tools/gen_tables.py", file=sys.stderr)
            sys.exit(1)
        print("tables match Unicode data", file=sys.stderr)
        return
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(text, encoding="utf-8", newline="\n")
    print(f"wrote {args.out}", file=sys.stderr)


if __name__ == "__main__":
    main()
