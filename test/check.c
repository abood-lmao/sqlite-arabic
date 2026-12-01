#include "arabic_internal.h"

#include <stdio.h>
#include <string.h>

/* Returns 0 when tokenization of s obeys the offset and round-trip rules.
   A non-zero return means the tokenizer disagreed with normalize/stem or
   produced an offset that is outside the input or mid-code-point. */

static int slice_is_utf8(const unsigned char *s, int n) {
  int i = 0;
  while (i < n) {
    uint32_t cp = 0;
    int len = arabic_utf8_decode(s + i, n - i, &cp);
    if (len < 0) return 0;
    i += len;
  }
  return 1;
}

typedef struct CheckState {
  const unsigned char *s;
  int n;
  const ArabicOptions *opt;
  int flags;
  int count;
  int bad;
  int unstemmed; /* tokens that matched normalization but not the stem */
  int unstemmed_at;
  char *err;
  int nerr;
} CheckState;

static int check_emit(void *ctx, const unsigned char *tok, int nTok, int start,
                      int end) {
  CheckState *c = (CheckState *)ctx;
  ArabicBuf got;
  unsigned char stemmed[2048];
  const unsigned char *want;
  int nWant;
  int ns;
  int last_ok;

  c->count++;
  /* The byte after the token may be a stray continuation byte. That byte is
     not part of the token; what matters is that [start, end) itself is a
     sequence of complete UTF-8 code points. */
  if (nTok <= 0 || start < 0 || end < start || end > c->n ||
      !slice_is_utf8(c->s + start, end - start)) {
    c->bad = 1;
    if (c->err && c->nerr > 0) {
      snprintf(c->err, (size_t)c->nerr, "bad span %d..%d nTok %d", start, end, nTok);
    }
    return 1;
  }
  arabic_buf_init(&got);
  if (arabic_normalize(c->opt, c->s + start, end - start, &got) != ARABIC_OK) {
    c->bad = 1;
    arabic_buf_free(&got);
    return 1;
  }
  want = got.p;
  nWant = got.n;
  if (c->opt->stem == ARABIC_STEM_LIGHT && got.n <= (int)sizeof stemmed) {
    ns = arabic_stem_light_utf8(got.p ? got.p : (const unsigned char *)"", got.n,
                                stemmed, (int)sizeof stemmed);
    if (ns >= 0) {
      want = stemmed;
      nWant = ns;
    }
  }
  if (nWant == nTok && (nWant == 0 || memcmp(want, tok, (size_t)nWant) == 0)) {
    arabic_buf_free(&got);
    return 0;
  }
  /* PREFIX skips stemming on the last token only. Record an unstemmed
     match and reject it after the scan unless it was that last token. */
  last_ok = 0;
  if ((c->flags & ARABIC_TOKENIZE_PREFIX) && got.n == nTok &&
      (got.n == 0 || (got.p && memcmp(got.p, tok, (size_t)nTok) == 0))) {
    c->unstemmed++;
    c->unstemmed_at = c->count;
    last_ok = 1;
  }
  if (!last_ok) {
    c->bad = 1;
    if (c->err && c->nerr > 0) {
      snprintf(c->err, (size_t)c->nerr, "round trip failed at %d", start);
    }
    arabic_buf_free(&got);
    return 1;
  }
  arabic_buf_free(&got);
  return 0;
}

int arabic_check(const unsigned char *s, int n, const ArabicOptions *opt,
                 int flags, char *err, int nerr) {
  ArabicOptions tmp;
  ArabicBuf norm;
  CheckState st;
  int rc;
  if (!opt) {
    arabic_options_default(&tmp);
    opt = &tmp;
  }
  if (n < 0 || (n > 0 && !s)) return 1;
  arabic_buf_init(&norm);
  rc = arabic_normalize(opt, s, n, &norm);
  arabic_buf_free(&norm);
  if (rc != ARABIC_OK) {
    if (err && nerr > 0) snprintf(err, (size_t)nerr, "normalize rc %d", rc);
    return 1;
  }
  memset(&st, 0, sizeof st);
  st.s = s;
  st.n = n;
  st.opt = opt;
  st.flags = flags;
  st.err = err;
  st.nerr = nerr;
  rc = arabic_tokenize(opt, s, n, flags, check_emit, &st);
  if (st.bad) return 1;
  if (st.unstemmed > 1 || (st.unstemmed == 1 && st.unstemmed_at != st.count)) {
    if (err && nerr > 0) {
      snprintf(err, (size_t)nerr, "prefix stemming skipped token %d of %d",
               st.unstemmed_at, st.count);
    }
    return 1;
  }
  if (rc != ARABIC_OK && rc != ARABIC_ABORT) {
    if (err && nerr > 0) snprintf(err, (size_t)nerr, "tokenize rc %d", rc);
    return 1;
  }
  return 0;
}
