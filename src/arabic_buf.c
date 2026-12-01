#include "arabic.h"

#include <stdlib.h>
#include <string.h>

void arabic_buf_init(ArabicBuf *b) {
  if (!b) return;
  b->p = 0;
  b->n = 0;
  b->cap = 0;
}

void arabic_buf_free(ArabicBuf *b) {
  if (!b) return;
  free(b->p);
  b->p = 0;
  b->n = 0;
  b->cap = 0;
}

int arabic_buf_reserve(ArabicBuf *b, int need) {
  int cap;
  unsigned char *p;
  if (!b || need < 0) return ARABIC_BADARG;
  if (need <= b->cap) return ARABIC_OK;
  cap = b->cap > 0 ? b->cap : 64;
  while (cap < need) {
    if (cap > (1024 * 1024 * 512)) return ARABIC_TOOBIG;
    cap *= 2;
  }
  p = (unsigned char *)realloc(b->p, (size_t)cap);
  if (!p) return ARABIC_NOMEM;
  b->p = p;
  b->cap = cap;
  return ARABIC_OK;
}

int arabic_buf_append(ArabicBuf *b, const unsigned char *s, int n) {
  int rc;
  if (!b || n < 0 || (n > 0 && !s)) return ARABIC_BADARG;
  if (n == 0) return ARABIC_OK;
  if (b->n > 1024 * 1024 * 512 - n) return ARABIC_TOOBIG;
  rc = arabic_buf_reserve(b, b->n + n);
  if (rc != ARABIC_OK) return rc;
  memcpy(b->p + b->n, s, (size_t)n);
  b->n += n;
  return ARABIC_OK;
}
