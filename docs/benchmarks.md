# Benchmarks

`bench/bench.py` indexes two Arabic corpora with `unicode61`, `arabic`, and
`arabic stem light`, then runs the same queries against each index.

```sh
python bench/bench.py            # 5 index runs and 50 query runs per tokenizer
python bench/bench.py --quick    # 1 index run and 10 query runs
```

The script needs the built extension in `build/`. It downloads the corpora into
`bench/data/` on the first run. That directory is ignored by git.

## Corpora

| Corpus | Source | License | Size |
| --- | --- | --- | --- |
| Quran | [Tanzil](https://tanzil.net/download/), "simple" script, full tashkeel, one verse per row | [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/); Tanzil asks that the text be copied verbatim, so the script reads it and never modifies the file | 6,236 rows, 1.29 MB |
| Arabic Wikipedia | Lead sections of 2,000 articles from the MediaWiki API, in title order starting at «ب», redirects excluded | [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) | 2,000 rows, 0.98 MB |

The two corpora are different on purpose. The Quran text carries every
haraka, which is the worst case for `unicode61`. Wikipedia is modern standard
Arabic without harakat, written carefully, with hamza seats and ة spelled out.
It is close to the best case for `unicode61`.

## Machine

- AMD Ryzen 5 3500, 6 cores, 32 GB RAM
- Windows 11 Home
- Python 3.13.3 (64-bit, python.org build) with its bundled SQLite 3.49.1
- Extension built by `build.ps1` with zig 0.17.1 (`-O2`)

Other builds were running on the machine during both runs. The two runs
below differ by up to 40 percent in absolute time. The order of the
tokenizers was the same in both. Treat the absolute numbers as rough and the
comparison as the result.

## What is measured

- **Index time**: one transaction of `INSERT INTO t(body) VALUES (?)` through
  `executemany`, median of five runs. It includes the Python call overhead,
  which is the same for every tokenizer.
- **MB/s**: corpus bytes (UTF-8) divided by index time.
- **Index size**: `sum(length(block))` from the `t_data` shadow table.
- **Distinct terms**: rows in an `fts5vocab` table of type `row`.
- **ms/query**: median time for the 20 queries, divided by 20. Each query is
  a quoted phrase, typed the way a search box is typed: no harakat, and the
  hamza often left off.

## Results

### Quran

| Tokenizer | Index time, run 1 | Index time, run 2 | MB/s (run 2) | Index size | Distinct terms | ms/query |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| unicode61 | 0.223 s | 0.128 s | 10.08 | 0.56 MB | 208 | 0.007 |
| arabic | 0.172 s | 0.116 s | 11.19 | 0.37 MB | 14,659 | 0.020 |
| arabic stem light | 0.177 s | 0.122 s | 10.58 | 0.32 MB | 10,622 | 0.022 |

`unicode61` has 208 distinct terms for a text with about 78,000 words. It
treats each haraka as a separator, so «بِسْمِ» is indexed as «ب», «س», and
«م». It emits 279,493 tokens for this corpus against 78,248 for `arabic`.
That is why it is slower to index here and why its index is larger: more,
shorter tokens. Its queries are faster because none of the 20 queries matches
anything, so there are no position lists to read.

| Query | unicode61 | arabic | arabic stem light |
| --- | ---: | ---: | ---: |
| الله | 0 | 1664 | 1968 |
| الرحمن | 0 | 156 | 167 |
| موسى | 0 | 124 | 129 |
| عيسى | 0 | 16 | 23 |
| الصلاة | 0 | 55 | 63 |
| الزكاة | 0 | 26 | 33 |
| الجنة | 0 | 54 | 166 |
| النار | 0 | 99 | 123 |
| الكتاب | 0 | 151 | 213 |
| الناس | 0 | 172 | 225 |
| السماء | 0 | 107 | 116 |
| الارض | 0 | 275 | 432 |
| يوم | 0 | 211 | 319 |
| قال | 0 | 371 | 449 |
| الذين | 0 | 738 | 928 |
| مؤمن | 0 | 11 | 189 |
| كفروا | 0 | 181 | 183 |
| رسول | 0 | 52 | 177 |
| القران | 0 | 43 | 121 |
| ابراهيم | 0 | 56 | 60 |

`arabic` without stemming finds a verse only when the word appears in that
exact form, after the orthographic folds. «مؤمن» finds 11 verses. With
`stem light` it also finds «المؤمنين», «مؤمنين», «المؤمنون», «للمؤمنين», and
«مؤمنة», 189 verses in all. «الله» goes from 1664 to 1968 for a worse reason:
Light10 reduces «الله» to «له», and «له» ("to him", 275 occurrences) is
already that stem. «والله» and «بالله» reduce to it too, which is correct,
but «له» is a different word. This is the over-stemming case described in
[design.md](design.md#light10).

### Arabic Wikipedia

| Tokenizer | Index time, run 1 | Index time, run 2 | MB/s (run 2) | Index size | Distinct terms | ms/query |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| unicode61 | 0.183 s | 0.136 s | 7.20 | 0.49 MB | 23,135 | 0.013 |
| arabic | 0.138 s | 0.104 s | 9.40 | 0.48 MB | 22,562 | 0.013 |
| arabic stem light | 0.156 s | 0.125 s | 7.87 | 0.38 MB | 15,045 | 0.018 |

Here the token counts are close (97,539 for `unicode61`, 95,441 for
`arabic`), and `arabic` was still faster to index in both runs. I have not
profiled why. Query time is the same for the two tokenizers without stemming.

| Query | unicode61 | arabic | arabic stem light |
| --- | ---: | ---: | ---: |
| مدينة | 244 | 245 | 337 |
| الولايات المتحدة | 132 | 132 | 136 |
| جامعة | 16 | 16 | 38 |
| كرة القدم | 8 | 8 | 368 |
| الحرب | 27 | 27 | 37 |
| الاردن | 0 | 3 | 5 |
| مصر | 40 | 40 | 83 |
| تاريخ | 38 | 38 | 137 |
| اللغة العربية | 2 | 2 | 3 |
| نهر | 14 | 14 | 17 |
| الدولة العثمانية | 3 | 3 | 5 |
| عاصمة | 19 | 19 | 57 |
| سكان | 36 | 36 | 427 |
| الفيلم | 37 | 37 | 68 |
| مسلسل | 46 | 46 | 57 |
| حزب | 14 | 14 | 37 |
| الاسلام | 0 | 6 | 24 |
| قرية | 219 | 219 | 343 |
| اسرائيل | 0 | 11 | 20 |
| الرياضة | 2 | 2 | 32 |

On careful modern text the folds matter less. Most counts are equal. The
differences are the hamza seats: «الأردن», «الإسلام», and «إسرائيل» are
written with the hamza, and a query typed without it finds nothing with
`unicode61`.

Stemming changes the picture more than folding does. «كرة القدم» goes from 8
to 368 because the stemmed phrase also matches «كرة قدم» without the article
(365 rows), and most of those are biographies that open with «لاعب كرة قدم»
(326 rows). «سكان» goes from 36 to 427. Light10 strips the suffix «ان» and
leaves «سك», so «سكانها» (325 occurrences) and «للسكان» match, which is
wanted, and so do «السكة» and «سكة» (railway), which are not. Whether the
extra rows help depends on the application, which is why stemming is off by
default.

## Reproducing

Build the extension first (`build.ps1` or `make`), then run
`python bench/bench.py`. The Wikipedia corpus is the state of those articles
on the day of the download, so a later download gives slightly different
counts. Delete `bench/data/` to download again.
