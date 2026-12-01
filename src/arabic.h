#ifndef ARABIC_H
#define ARABIC_H

#include <stdint.h>

/* 0.1.0 — keep in sync with python/pyproject.toml and CHANGELOG.md. */
#define ARABIC_VERSION "0.1.0"

#define ARABIC_OK 0
#define ARABIC_NOMEM 1
#define ARABIC_BADARG 2
#define ARABIC_TOOBIG 3
/* The token callback asked to stop. Not a failure of the tokenizer. */
#define ARABIC_ABORT 4

#define ARABIC_STEM_NONE 0
#define ARABIC_STEM_LIGHT 1

/* Same values as the FTS5_TOKENIZE_* flags. */
#define ARABIC_TOKENIZE_QUERY 0x0001
#define ARABIC_TOKENIZE_PREFIX 0x0002
#define ARABIC_TOKENIZE_DOCUMENT 0x0004
#define ARABIC_TOKENIZE_AUX 0x0008

typedef struct ArabicOptions {
  int diacritics;      /* 1: strip Arabic harakat and Quranic marks */
  int tatweel;         /* 1: strip U+0640 and tatweel variants */
  int alef;            /* 1: أ إ آ ٱ -> ا */
  int teh;             /* 1: ة -> ه */
  int alef_maksura;    /* 1: ى -> ي */
  int hamza;           /* 1: ؤ -> و and ئ -> ي */
  int persian;         /* 1: fold Persian/Urdu lookalikes */
  int digits;          /* 1: Arabic-Indic digits -> ASCII */
  int case_fold;       /* 1: Unicode simple lowercase, every cased script */
  int latin_diacritics;/* 1: strip accents from Latin letters */
  int presentation;    /* 1: expand Arabic presentation forms */
  int stem;            /* ARABIC_STEM_NONE or ARABIC_STEM_LIGHT */
} ArabicOptions;

/* Fills every field. Required before arabic_options_parse(), which only
   overlays the keys that appear in the string. */
void arabic_options_default(ArabicOptions *opt);

/* spec is a whitespace-separated list of "key value" pairs, or NULL.
   Returns ARABIC_BADARG and writes err on an unknown key or value. */
int arabic_options_parse(ArabicOptions *opt, const char *spec,
                         char *err, int nerr);

/* azArg is already split, as FTS5 passes tokenizer arguments. nArg must
   be even. */
int arabic_options_parse_argv(ArabicOptions *opt, int nArg,
                              const char *const *azArg,
                              char *err, int nerr);

typedef struct ArabicBuf {
  unsigned char *p;
  int n;
  int cap;
} ArabicBuf;

void arabic_buf_init(ArabicBuf *b);
void arabic_buf_free(ArabicBuf *b);
int arabic_buf_reserve(ArabicBuf *b, int need);
int arabic_buf_append(ArabicBuf *b, const unsigned char *s, int n);

/* Character normalization only: no tokenization and no stemming.
   Separators are copied unchanged. Invalid UTF-8 bytes are copied
   unchanged. Ignored format characters are dropped. *out is appended to;
   the caller clears or initializes it. */
int arabic_normalize(const ArabicOptions *opt,
                     const unsigned char *in, int nIn,
                     ArabicBuf *out);

/* Callback return non-zero stops tokenization. start/end are byte offsets
   into the original input, suitable for FTS5 highlight(). The token text
   is the normalized (and possibly stemmed) form, not a slice of in. */
typedef int (*ArabicEmitFn)(void *ctx, const unsigned char *tok, int nTok,
                            int start, int end);

/* When ARABIC_TOKENIZE_PREFIX is set, the last token is not stemmed.
   Light10 never emits an empty token: if stemming would remove the whole
   word, the normalized form is kept. */
int arabic_tokenize(const ArabicOptions *opt,
                    const unsigned char *in, int nIn,
                    int flags, ArabicEmitFn emit, void *ctx);

/* Light10 on one already-normalized token. Does not normalize.
   Writes at most nIn bytes (stemming only deletes). Returns the number
   of bytes written, or -1 if outCap is too small or arguments are bad.
   A non-empty input never produces an empty output. */
int arabic_stem_light_utf8(const unsigned char *in, int nIn,
                           unsigned char *out, int outCap);

const char *arabic_version(void);

#endif
