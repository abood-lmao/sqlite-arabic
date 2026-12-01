# Design

This note is the map of the C code. It explains the Arabic orthography that
the tokenizer is compensating for, how the bytes are decoded, how an FTS5
tokenizer is called, and why the defaults are what they are.

## What goes wrong in search

Arabic is written with a small set of letters and a large set of optional
marks. Two strings can be the same word and still fail a byte comparison:

| What the reader sees | What differs in Unicode |
| --- | --- |
| ا أ إ آ ٱ | five code points for alef |
| ة and ه | teh marbuta and heh, often swapped at the end of a word |
| ى and ي | alef maksura and yeh |
| كِتاب and كتاب | harakat (here kasra) on the first letter |
| كتـــاب and كتاب | tatweel, U+0640, between the letters |
| ﻻ and لا | a presentation-form ligature versus the two letters |
| ۱۲۳ and 123 | Eastern Arabic-Indic digits versus ASCII |
| کتاب and كتاب | Persian kaf and yeh, common when the keyboard layout is Persian |

A reader searching for «إلى المدرسة» will also accept «الى المدرسه». A search
that does not fold those letters misses the document.

SQLite's built-in `unicode61` tokenizer makes this worse before it makes it
better. Its token characters are the Unicode letter and number categories.
Harakat are nonspacing marks (category Mn), so `unicode61` treats each one as
a separator: «كِتَابٌ» is indexed as three tokens, «ك», «ت», and «اب», and a
search for «كتاب» does not find it. Its `remove_diacritics` option only
applies to Latin letters. It also does not fold alef, teh marbuta, alef
maksura, tatweel, presentation forms, Persian letters, or Arabic-Indic digits.
The comparison in the README is the measurement of that gap, not a
description of it.

## Orthography, briefly

The letters that carry the word are in the Arabic block, roughly U+0621
through U+064A, plus the extensions used by Persian, Urdu, and other languages
that share the script. Harakat sit on top of those letters: fatha, damma,
kasra, shadda, sukun, tanwin, and the Quranic annotation marks. They are
optional in almost all modern text. A newspaper does not write them. A Quran
copy writes all of them. A search box almost never contains them.

Tatweel (ـ) is not a haraka. Unicode calls it a modifier letter. It is
justification, the way some Latin fonts stretch a word. It has to be deleted
or «كتـــاب» will not match «كتاب».

The hamza is written on a seat: أ on alef, إ under alef, ؤ on waw, ئ on yeh,
or alone as ء. For search, the alef seats are the ones that cause misses,
because people leave the hamza off. Folding ؤ and ئ is a further choice and
is off by default: «سؤال» and «سوال» are not the same spelling in careful text.

ة versus ه is a real trade-off. In «مكتبة» the ة is part of the spelling. In
informal writing and in a lot of OCR the same word is «مكتبه». Folding them
makes those match, and it also makes some unrelated endings look alike. The
default is to fold, because a search tokenizer that keeps the distinction
reproduces the failure this project exists to fix. Set `teh 0` when the
distinction matters more than the recall.

ى versus ي is the same kind of choice, and the default is to fold. «على» and
«علي» are both common for the preposition.

Persian and Urdu add letters that look like Arabic letters and are not:
ی (U+06CC) versus ي (U+064A), ک (U+06A9) versus ك (U+0643), ہ (U+06C1) versus
ه. Arabic text typed on a Persian keyboard contains these. The `persian`
option folds the lookalikes listed in the README. It does not fold گ پ چ ژ,
which are different consonants, not keyboard substitutes for Arabic letters.

## UTF-8

The tokenizer never calls a C string function on the input. FTS5 passes a
pointer and a length, and the length is the only bound.

`arabic_utf8_decode` in `src/arabic_utf8.c` reads one scalar value or reports
that the bytes at the cursor are not one. It rejects:

- a truncated sequence at the end of the buffer
- a continuation byte where a lead byte is required
- an overlong encoding (a long form of a character that has a shorter form)
- UTF-16 surrogate code points (U+D800 through U+DFFF)
- anything above U+10FFFF

On failure the caller advances one byte. In the tokenizer that byte is a
separator, so `كت\xFFاب` is two tokens. In `arabic_normalize` the byte is
copied unchanged, so the function is total: it does not drop data it cannot
name, and it does not read past the length.

The check matters because an overlong encoding of an ASCII byte, or of alef,
would otherwise sneak a character through a filter that looked at the decoded
value only. Rejecting overlong forms is the usual UTF-8 rule, and it is also
what keeps the decoder from inventing letters that were not in the input.

## How FTS5 calls a tokenizer

A tokenizer is three functions, registered by name. The header comments in
`include/sqlite3.h` are the specification. The short version:

`xCreate` receives the argument list from `tokenize = 'arabic diacritics 0'`.
FTS5 has already split that list on whitespace, so the arguments are
`diacritics` and `0`. `xCreate` parses them into an `ArabicOptions` and stores
that on the tokenizer object. A bad option returns `SQLITE_ERROR` and no
object.

`xDelete` frees the object. FTS5 calls it once for each successful `xCreate`.

`xTokenize` receives the text, its length, and a flag:

| Flag | When |
| --- | --- |
| `FTS5_TOKENIZE_DOCUMENT` | a row is being inserted or deleted |
| `FTS5_TOKENIZE_QUERY` | a MATCH expression is being parsed |
| `FTS5_TOKENIZE_QUERY \| FTS5_TOKENIZE_PREFIX` | the last token of this call is a prefix (`كتاب*`) |
| `FTS5_TOKENIZE_AUX` | an auxiliary function asked to tokenize |

For each token, `xTokenize` calls the callback with the token bytes, the
token length, and two offsets. The offsets are byte offsets into the original
text, not into the normalized string. `highlight()` and `snippet()` slice the
stored document with those offsets. If the offsets pointed into a temporary
normalized buffer, the highlight would be the wrong bytes, or it would read
off the end of the document.

SQLite 3.47 added `fts5_tokenizer_v2`, which also passes a locale. This
extension registers the original `fts5_tokenizer` through `xCreateTokenizer`.
Newer versions of FTS5 still accept it, and older ones accept only it, so one
binary loads in the SQLite 3.49 that Python 3.13 on Windows bundles, in the
3.45 on Ubuntu 24.04, and in 3.54. The tokenizer does not change its behavior
by locale. The orthographic folds are properties of the script, not of a
region setting.

The symbol the loader looks up is `sqlite3_arabic_init`, derived from the
library name `arabic`. `SQLITE_EXTENSION_INIT2` stores the `sqlite3_api`
pointer. Every `sqlite3_*` call in `src/arabic_fts.c` goes through that
pointer, so the extension is not linked against `sqlite3.c`.

## Static linking

The loadable build exports `sqlite3_arabic_init`. To compile the tokenizer
into an application instead, link the seven files in `src/` (or
`build/libarabic.a` from `make static`, or the `arabic_static` CMake target)
and register the entry point before opening a connection:

```c
sqlite3_auto_extension((void (*)(void))sqlite3_arabic_init);
```

`sqlite3_auto_extension` passes the API table to the entry point, so the same
object code works without `SQLITE_CORE`. Define `SQLITE_CORE` only when
`src/arabic_fts.c` is compiled as part of SQLite itself and you call
`sqlite3_arabic_init(db, 0, 0)` directly; without `SQLITE_CORE` that call
would store a null API table. SQLite has to be compiled with
`SQLITE_ENABLE_FTS5`. `examples/static_app.c` is a complete program, and
`make static-example` or `build.ps1 -Shell` builds and runs it.

## From bytes to tokens

`arabic_tokenize` walks the input once and records spans, then normalizes each
span.

A span starts at a letter or digit. It continues through letters, digits,
marks, and tatweel. A separator ends it. Separators are everything that is
not a letter, digit, mark, tatweel, or an ignored format character: spaces,
ASCII punctuation, symbols, and the Arabic punctuation `، ؛ ؟ « »`. Those code
points are separators because they are not in the letter or mark ranges, not
because of a special case. The tests lock the Arabic ones in.

A span also ends where the script changes between an Arabic letter and a
letter of another script. Arabic writes the conjunction و and the preposition
ل attached to the next word, and news text does that to Latin words too:
«وMicrosoft», «لـAPI». Without the split the token is «وmicrosoft» and a
search for `Microsoft` misses it. Digits do not count as either script, so
«عام2026» and «H1N1» stay one token each.

`arabic_class` decides in this order: ASCII, the ignored format characters,
tatweel, Arabic and Latin combining marks, digits and Arabic letters, the
presentation-form table, and finally the generated ranges for other scripts.

Ignored characters do not end a span and do not appear in the token. The set
is ZWJ (U+200D), ZWNJ (U+200C), the Arabic letter mark (U+061C), LRM, RLM,
the bidi embedding, override, and isolate controls, the word joiner, and
U+FEFF. A ZWJ between two letters stays inside the span, so the offsets
cover it and the token text does not contain it. A ZWJ after the
last letter is not included in the offset: the span end is the end of the
last letter, digit, mark, or tatweel. Highlight then does not swallow a
format character that was only trailing.

The token text is `arabic_emit_cp` applied to each code point in the span.
The order for one code point is:

1. If `presentation` is on and the code point is in the generated table,
   replace it with the expansion from UnicodeData, then handle each resulting
   code point from step 2. The table is already fully expanded, so this does
   not recurse.
2. Drop the code point if it is an ignored format character, a tatweel and
   `tatweel` is on, an Arabic mark and `diacritics` is on, or a Latin
   combining mark and `latin_diacritics` is on.
3. Fold digits, then Persian lookalikes, then alef seats, then teh marbuta,
   then alef maksura, then ؤ/ئ if `hamza` is on, then case and Latin accents.

Presentation forms are expanded before the alef fold, so U+FEF5 (lam + alef
with madda) becomes «لا» when `alef` is on and «لآ» when it is off.

`arabic_normalize` is the same mapping over a whole string, with separators
copied through unchanged and no stemming. It is what you want in an expression
index or a LIKE comparison. It is not what FTS5 stores. FTS5 stores the
tokens.

## The presentation-form table

Arabic text extracted from a PDF is sometimes stored as presentation forms:
the initial, medial, final, and isolated shapes, and ligatures such as ﻻ
(U+FEFB) and ﷲ (U+FDF2). Unicode gives each of these a compatibility
decomposition in `UnicodeData.txt`. `tools/gen_tables.py` reads that file and
writes `src/arabic_tables.h`. The committed header says which Unicode version
it came from. Regenerating is a diff, not a manual edit.

U+FDF2 expands to alef + lam + lam + heh, which is «الله». U+FDFD, the
bismillah ligature, has no decomposition in UnicodeData. The tokenizer leaves
it as a symbol, so it is a separator, not the words of the bismillah. Inventing
a decomposition that Unicode does not publish would make the table unreproducible.

The fold table in the same header has the simple lowercase mapping for every
cased letter outside the Arabic blocks, and for Latin letters also the
canonical base letter. `case 1` uses the lowercase. `latin_diacritics 1` uses
the base, so «É» becomes «e». Only Latin letters get a base: in Russian «й»
and «и» are different letters, so Cyrillic and Greek are lowercased and keep
their marks. Compatibility ligatures such as «æ» are not split. That matches
"remove diacritics", not full casefolding.

The last table is a list of ranges for letters, numbers, private-use
characters, and combining marks in every other script, built from the general
category in UnicodeData. It is what keeps «Москва», «שלום», «中文», and
«हिन्दी» in the index as tokens instead of separators. UnicodeData stores
CJK ideographs and Hangul syllables as a First/Last pair of lines, and the
generator expands those pairs into ranges. The Arabic blocks are left out of
this table on purpose: they are classified by the hand-written ranges in
`src/arabic_norm.c`, and one source of truth per code point is easier to
audit than two.

`tools/gen_tables.py` also checks the hand-written Arabic letter ranges in
`arabic_is_arabic_letter` against Unicode category L. Tatweel and the small
Quranic letters are category L and are intentionally absent from the letter
ranges. They are classified as tatweel or as marks. A future Unicode that adds
a letter outside those ranges fails `python tools/gen_tables.py --check`.

## Offsets

For «كِتاب» the bytes are kaf, kasra, teh, alef, beh. The token text is
«كتاب». The start offset is the first byte of kaf and the end offset is the
byte after beh, so the kasra is inside the span. `highlight()` prints
«كِتاب», which is what was stored.

The same rule is why a prefix query can be surprising once stemming is on.
The index contains the stemmed token. The prefix is matched against that
string, and the prefix itself is not stemmed. See the stemmer section.

## Light10

Stemming is off by default. The folds above fix the orthographic misses
without merging different words. Light10 does merge different words, on
purpose, and it sometimes merges the wrong ones. Turning it on is a recall
decision. The option is `stem light`. `stem none` is the default.

The algorithm is the light stemmer of Larkey, Ballesteros, and Connell:

- Leah S. Larkey, Lisa Ballesteros, and Margaret E. Connell. "Improving
  Stemming for Arabic Information Retrieval: Light Stemming and Co-occurrence
  Analysis." SIGIR 2002.
- The same authors, "Light Stemming for Arabic Information Retrieval," in
  *Arabic Computational Morphology*, Springer, 2007.

Light10, as used by the UMass stemmer and described again in their later
retrieval reports, is three steps on the already-normalized word. Lengths are
in Unicode code points.

1. If the word starts with و and at least three characters would remain,
   delete the و. The stricter limit is because many words start with waw.
   «ولد» stays «ولد» (two characters would remain). «والكتاب» loses the و.
2. Delete one definite article, the first match of وال، فال، بال، كال، لل، ال,
   if at least two characters would remain.
3. Walk the suffix list once, in this order: ها، ان، ات، ون، ين، يه، ية، ه،
   ة، ي. Delete each one that sits at the end if at least two characters would
   remain. The list is not restarted, so a longer suffix is not considered
   again after a shorter one has been removed. More than one suffix can go.
   The 2002 paper says to go through the list once, removing any suffix found
   at the end of the word. «سياراتها» loses ها and then ات, and the stem is
   «سيار».

Both ة and ه are in the list, and both يه and ية, so the stemmer still strips
the feminine ending when `teh` is off. With the default folds, ة has already
become ه and ى has already become ي before the stemmer runs. A final alef
maksura is therefore a final yeh, and the yeh suffix can remove it.

The stemmer never returns an empty string for a non-empty token. The length
rules already prevent it (nothing is deleted unless two or three characters
remain). The code keeps the normalized token if a future change to the rules
would produce an empty result. A token with no Arabic letter is returned
unchanged, so English words in a mixed document are only case-folded.

Examples, with the default folds applied first:

| Word | Stem | Note |
| --- | --- | --- |
| الكتاب | كتاب | the article goes |
| والكتاب | كتاب | waw, then the article |
| المدرسة | مدرس | article, then ة |
| المدرسون | مدرس | article, then ون |
| بالمكتبة | مكتب | بال, then ة |
| كتب | كتب | nothing to strip |
| كاتب | كاتب | not conflated with كتاب |
| ولد | ولد | waw kept |
| والدين | دين | و then ال. This spelling is «and the religion», not «الوالدين» ("the parents") |
| على | عل | ى became ي, and ي is a suffix |
| عربي | عرب | the final yeh is stripped |
| الله | له | the article matches, and ه cannot be stripped without leaving one character |

«كتاب», «كاتب», and «كتب» stay different. Light stemming does not recover
broken plurals or the vowel pattern that relates a root to its forms. That is
the point of a light stemmer, and it is why a root stemmer is not a drop-in
improvement: it merges more, including pairs a search usually wants apart.

With `stem light`, a prefix query is applied to the stem, and the prefix is
not itself stemmed. «المدرسة» is indexed as «مدرس», so `مدرس*` matches and
`المدر*` does not. Without stemming, the indexed token is «المدرسه», so
`المدر*` matches and `مدرس*` does not. The Python tests cover both.

## Defaults

| Option | Default | Why |
| --- | --- | --- |
| diacritics | 1 | Harakat are optional in the text people search. |
| tatweel | 1 | It is justification, and `unicode61` keeps it. |
| alef | 1 | The most common Arabic miss. |
| teh | 1 | ة/ه variation is common enough that leaving it off recreates the miss. Set `teh 0` to keep the distinction. |
| alef_maksura | 1 | Same reason for ى/ي. |
| hamza | 0 | ؤ and ئ are a harsher fold than the alef seats. |
| persian | 1 | Persian kaf and yeh show up in Arabic text from the keyboard. Distinct consonants are not folded. |
| digits | 1 | ١٢٣ and 123 are the same number. |
| case | 1 | Mixed documents should match `Hello` and `hello`. |
| latin_diacritics | 1 | `unicode61` removes Latin diacritics by default, so switching tokenizers does not cost Latin matches. |
| presentation | 1 | Presentation forms are shapes of the same letters. |
| stem | none | Light10 changes which documents match, including the over-stemming above. |

## Memory

The core uses `malloc` and `free`. Each `arabic_tokenize` call allocates its
span list and two reusable buffers and frees them before returning, including
when the callback stops the scan. There is no process-global mutable state.
The Unicode tables are `static const`.

The FTS wrapper allocates the tokenizer object with `sqlite3_malloc` and frees
it in `xDelete`. The table-valued function frees its cursor buffers in
`xClose`. Token text passed to SQLite for the JSON result is handed over with
`free` as the destructor. Column values from the cursor are copied
(`SQLITE_TRANSIENT`) because the cursor still owns the buffer.

A token or a document that would need a buffer past 512 MiB returns
`ARABIC_TOOBIG` instead of wrapping the size calculation.

## What this is not

It is not a morphological analyzer. It does not find a root, and it does not
know that «كتب» is the plural of «كتاب». It does not remove stopwords. It does
not segment clitics beyond the single article and the single waw that Light10
defines. Dialect spellings that are not in the fold list («إيش», «هلق»,
«وين») stay as written.

Those are separate products. The tokenizer's job is to make the common
orthographic variants of a word compare equal, and, if you ask, to apply one
published light stemmer with its published limits.
