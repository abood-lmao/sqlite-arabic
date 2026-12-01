#include "arabic_internal.h"

#include <stdlib.h>
#include <string.h>

/* Light10 (Larkey, Ballesteros & Connell, 2002/2007).
   A leading waw is removed only when 3 characters remain, because many
   real words start with waw. A definite article is removed when 2 remain.
   Suffixes are tried once, in this order, and every match that leaves 2
   characters is removed. Later suffixes see the shortened word, so more
   than one suffix can go, but an earlier (longer) suffix is not retried. */

static const uint32_t kWal[] = {0x0648, 0x0627, 0x0644};
static const uint32_t kFal[] = {0x0641, 0x0627, 0x0644};
static const uint32_t kBal[] = {0x0628, 0x0627, 0x0644};
static const uint32_t kKal[] = {0x0643, 0x0627, 0x0644};
static const uint32_t kLl[] = {0x0644, 0x0644};
static const uint32_t kAl[] = {0x0627, 0x0644};

static const uint32_t kHa[] = {0x0647, 0x0627};
static const uint32_t kAn[] = {0x0627, 0x0646};
static const uint32_t kAt[] = {0x0627, 0x062A};
static const uint32_t kWn[] = {0x0648, 0x0646};
static const uint32_t kYn[] = {0x064A, 0x0646};
static const uint32_t kYh[] = {0x064A, 0x0647};
static const uint32_t kYtm[] = {0x064A, 0x0629};
static const uint32_t kH[] = {0x0647};
static const uint32_t kTm[] = {0x0629};
static const uint32_t kY[] = {0x064A};

typedef struct Affix {
  const uint32_t *cp;
  int n;
} Affix;

static const Affix kArticles[] = {
    {kWal, 3}, {kFal, 3}, {kBal, 3}, {kKal, 3}, {kLl, 2}, {kAl, 2},
};

static const Affix kSuffixes[] = {
    {kHa, 2}, {kAn, 2}, {kAt, 2}, {kWn, 2}, {kYn, 2},
    {kYh, 2}, {kYtm, 2}, {kH, 1}, {kTm, 1}, {kY, 1},
};

static int starts_with(const uint32_t *s, int n, const uint32_t *p, int pn) {
  int i;
  if (n < pn) return 0;
  for (i = 0; i < pn; i++) {
    if (s[i] != p[i]) return 0;
  }
  return 1;
}

static int ends_with(const uint32_t *s, int n, const uint32_t *p, int pn) {
  int i;
  if (n < pn) return 0;
  for (i = 0; i < pn; i++) {
    if (s[n - pn + i] != p[i]) return 0;
  }
  return 1;
}

static void light10(uint32_t *s, int *len) {
  int i;
  int n = *len;
  if (n >= 4 && s[0] == 0x0648) {
    memmove(s, s + 1, (size_t)(n - 1) * sizeof(uint32_t));
    n -= 1;
  }
  for (i = 0; i < (int)(sizeof kArticles / sizeof kArticles[0]); i++) {
    int pn = kArticles[i].n;
    if (starts_with(s, n, kArticles[i].cp, pn) && n - pn >= 2) {
      n -= pn;
      memmove(s, s + pn, (size_t)n * sizeof(uint32_t));
      break;
    }
  }
  for (i = 0; i < (int)(sizeof kSuffixes / sizeof kSuffixes[0]); i++) {
    int pn = kSuffixes[i].n;
    if (ends_with(s, n, kSuffixes[i].cp, pn) && n - pn >= 2) {
      n -= pn;
    }
  }
  *len = n;
}

int arabic_stem_light_utf8(const unsigned char *in, int nIn,
                           unsigned char *out, int outCap) {
  uint32_t *cps = 0;
  int ncp = 0;
  int i = 0;
  int arabic = 0;
  int invalid = 0;
  int nOut = 0;
  if (nIn < 0 || outCap < 0) return -1;
  if (nIn == 0) return 0;
  if (!in || !out) return -1;
  if (nIn > 1024 * 1024 * 16) return -1;
  cps = (uint32_t *)malloc((size_t)nIn * sizeof(uint32_t));
  if (!cps) return -1;
  while (i < nIn) {
    uint32_t cp = 0;
    int len = arabic_utf8_decode(in + i, nIn - i, &cp);
    if (len < 0) {
      invalid = 1;
      break;
    }
    if (arabic_is_arabic_letter(cp)) arabic = 1;
    cps[ncp++] = cp;
    i += len;
  }
  if (invalid || !arabic) {
    free(cps);
    if (outCap < nIn) return -1;
    memcpy(out, in, (size_t)nIn);
    return nIn;
  }
  light10(cps, &ncp);
  if (ncp <= 0) {
    /* Length rules make this unreachable. Keep the input anyway. */
    free(cps);
    if (outCap < nIn) return -1;
    memcpy(out, in, (size_t)nIn);
    return nIn;
  }
  for (i = 0; i < ncp; i++) {
    unsigned char tmp[4];
    int n = arabic_utf8_encode(cps[i], tmp);
    if (n <= 0) continue;
    if (nOut > outCap - n) {
      free(cps);
      return -1;
    }
    memcpy(out + nOut, tmp, (size_t)n);
    nOut += n;
  }
  free(cps);
  if (nOut == 0) {
    if (outCap < nIn) return -1;
    memcpy(out, in, (size_t)nIn);
    return nIn;
  }
  return nOut;
}
