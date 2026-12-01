#include "arabic_internal.h"

#include <stdlib.h>
#include <string.h>

typedef struct Span {
  int start;
  int end;
} Span;

static int span_add(Span **a, int *n, int *cap, int start, int end) {
  Span *grown;
  int c;
  if (*n >= *cap) {
    /* Doubling stops at 512 MiB so the size calculation cannot wrap. */
    if (*cap <= 0) {
      c = 32;
    } else if (*cap > (1024 * 1024 * 256) / (int)sizeof(Span)) {
      return ARABIC_TOOBIG;
    } else {
      c = *cap * 2;
    }
    grown = (Span *)realloc(*a, (size_t)c * sizeof(Span));
    if (!grown) return ARABIC_NOMEM;
    *a = grown;
    *cap = c;
  }
  (*a)[*n].start = start;
  (*a)[*n].end = end;
  (*n)++;
  return ARABIC_OK;
}

static int stem_into(const unsigned char *in, int nIn, ArabicBuf *out) {
  unsigned char stack[512];
  unsigned char *tmp = stack;
  unsigned char *heap = 0;
  int n, rc;
  out->n = 0;
  if (nIn < 0) return ARABIC_BADARG;
  if (nIn == 0) return ARABIC_OK;
  /* arabic_stem_light_utf8 refuses inputs past 16 MiB. That is too big,
     not an allocation failure. */
  if (nIn > 16 * 1024 * 1024) return ARABIC_TOOBIG;
  if (nIn > (int)sizeof stack) {
    heap = (unsigned char *)malloc((size_t)nIn);
    if (!heap) return ARABIC_NOMEM;
    tmp = heap;
  }
  n = arabic_stem_light_utf8(in, nIn, tmp, nIn);
  if (n < 0) {
    free(heap);
    return ARABIC_NOMEM;
  }
  if (n == 0) {
    rc = arabic_buf_append(out, in, nIn);
  } else {
    rc = arabic_buf_append(out, tmp, n);
  }
  free(heap);
  return rc;
}

int arabic_tokenize(const ArabicOptions *opt, const unsigned char *in, int nIn,
                    int flags, ArabicEmitFn emit, void *ctx) {
  ArabicOptions tmp;
  Span *spans = 0;
  int nspans = 0;
  int cap = 0;
  int i = 0;
  int si;
  int rc = ARABIC_OK;
  ArabicBuf norm;
  ArabicBuf stemmed;
  if (!opt) {
    arabic_options_default(&tmp);
    opt = &tmp;
  }
  if (nIn < 0 || (nIn > 0 && !in) || !emit) return ARABIC_BADARG;
  arabic_buf_init(&norm);
  arabic_buf_init(&stemmed);

  while (i < nIn) {
    uint32_t cp = 0;
    int len = arabic_utf8_decode(in + i, nIn - i, &cp);
    int start, end, script;
    if (len < 0) {
      i += 1;
      continue;
    }
    if (arabic_class(cp) != ARABIC_CLASS_BASE) {
      i += len;
      continue;
    }
    start = i;
    end = i + len;
    script = arabic_script(cp);
    i += len;
    while (i < nIn) {
      int len2 = arabic_utf8_decode(in + i, nIn - i, &cp);
      int cls;
      if (len2 < 0) break;
      cls = arabic_class(cp);
      if (cls == ARABIC_CLASS_SEP) break;
      /* و and ل are written attached to the next word, also before a Latin
         word (وMicrosoft). Ending the token where the script changes lets
         a search for the Latin word find it. */
      if (cls == ARABIC_CLASS_BASE) {
        int s = arabic_script(cp);
        if (s != ARABIC_SCRIPT_NEUTRAL) {
          if (script != ARABIC_SCRIPT_NEUTRAL && s != script) break;
          script = s;
        }
      }
      i += len2;
      /* Trailing joiners are not part of the highlight span. A joiner
         between two letters is, because a later base extends end past it. */
      if (cls != ARABIC_CLASS_IGNORE) end = i;
    }
    rc = span_add(&spans, &nspans, &cap, start, end);
    if (rc != ARABIC_OK) goto done;
  }

  for (si = 0; si < nspans; si++) {
    int j = spans[si].start;
    int end = spans[si].end;
    int do_stem;
    const unsigned char *tok;
    int nTok;
    norm.n = 0;
    while (j < end) {
      uint32_t cp = 0;
      int len = arabic_utf8_decode(in + j, end - j, &cp);
      if (len < 0) {
        j += 1;
        continue;
      }
      rc = arabic_emit_cp(opt, cp, &norm);
      if (rc != ARABIC_OK) goto done;
      j += len;
    }
    if (norm.n == 0) continue;
    do_stem = opt->stem == ARABIC_STEM_LIGHT;
    if ((flags & ARABIC_TOKENIZE_PREFIX) && si == nspans - 1) do_stem = 0;
    tok = norm.p;
    nTok = norm.n;
    if (do_stem) {
      rc = stem_into(norm.p, norm.n, &stemmed);
      if (rc != ARABIC_OK) goto done;
      if (stemmed.n > 0) {
        tok = stemmed.p;
        nTok = stemmed.n;
      }
    }
    if (nTok <= 0) continue;
    if (emit(ctx, tok, nTok, spans[si].start, spans[si].end) != 0) {
      rc = ARABIC_ABORT;
      goto done;
    }
  }

done:
  free(spans);
  arabic_buf_free(&norm);
  arabic_buf_free(&stemmed);
  return rc;
}
