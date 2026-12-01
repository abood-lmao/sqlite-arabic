#include "arabic_internal.h"
#include "check.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_pass = 0;
static int g_fail = 0;

static void pass(void) { g_pass++; }

static void fail(const char *name, const char *detail) {
  fprintf(stderr, "FAIL %s%s%s\n", name, detail ? ": " : "", detail ? detail : "");
  g_fail++;
}

static void expect_norm(const char *name, const char *opts, const char *in,
                        const char *want) {
  ArabicOptions o;
  ArabicBuf b;
  char err[128];
  int rc;
  arabic_options_default(&o);
  err[0] = 0;
  if (opts && opts[0]) {
    rc = arabic_options_parse(&o, opts, err, (int)sizeof err);
    if (rc != ARABIC_OK) {
      fail(name, err);
      return;
    }
  }
  arabic_buf_init(&b);
  rc = arabic_normalize(&o, (const unsigned char *)in, (int)strlen(in), &b);
  if (rc != ARABIC_OK) {
    fail(name, "normalize error");
  } else if ((size_t)b.n != strlen(want) ||
             (b.n > 0 && memcmp(b.p, want, (size_t)b.n) != 0)) {
    fprintf(stderr, "FAIL %s\n  got  (%d) %.*s\n  want (%d) %s\n", name, b.n, b.n,
            b.p ? (char *)b.p : "", (int)strlen(want), want);
    g_fail++;
  } else {
    pass();
  }
  arabic_buf_free(&b);
}

typedef struct Cap {
  char text[32][80];
  int start[32];
  int end[32];
  int n;
} Cap;

static int capture(void *ctx, const unsigned char *tok, int nTok, int start, int end) {
  Cap *c = (Cap *)ctx;
  int n = nTok;
  if (c->n >= 32) return 1;
  if (n > 79) n = 79;
  memcpy(c->text[c->n], tok, (size_t)n);
  c->text[c->n][n] = 0;
  c->start[c->n] = start;
  c->end[c->n] = end;
  c->n++;
  return 0;
}

static void expect_tokens(const char *name, const char *opts, const char *in,
                          int flags, const char *joined) {
  ArabicOptions o;
  Cap cap;
  char buf[512];
  int i, used = 0;
  char err[128];
  arabic_options_default(&o);
  if (opts && arabic_options_parse(&o, opts, err, (int)sizeof err) != ARABIC_OK) {
    fail(name, err);
    return;
  }
  memset(&cap, 0, sizeof cap);
  if (arabic_tokenize(&o, (const unsigned char *)in, (int)strlen(in), flags, capture,
                      &cap) != ARABIC_OK &&
      cap.n == 0) {
    fail(name, "tokenize error");
    return;
  }
  buf[0] = 0;
  for (i = 0; i < cap.n; i++) {
    int k = snprintf(buf + used, sizeof buf - (size_t)used, "%s%s", i ? "|" : "", cap.text[i]);
    if (k < 0 || used + k >= (int)sizeof buf) {
      fail(name, "overflow");
      return;
    }
    used += k;
  }
  if (strcmp(buf, joined) != 0) {
    fprintf(stderr, "FAIL %s\n  got  %s\n  want %s\n", name, buf, joined);
    g_fail++;
  } else {
    pass();
  }
}

static void expect_span(const char *name, const char *in, int which, int start, int end,
                        const char *tok) {
  ArabicOptions o;
  Cap cap;
  arabic_options_default(&o);
  memset(&cap, 0, sizeof cap);
  arabic_tokenize(&o, (const unsigned char *)in, (int)strlen(in), 0, capture, &cap);
  if (which >= cap.n || cap.start[which] != start || cap.end[which] != end ||
      strcmp(cap.text[which], tok) != 0) {
    fprintf(stderr, "FAIL %s span %d got '%s' %d..%d (n=%d)\n", name, which,
            which < cap.n ? cap.text[which] : "?", which < cap.n ? cap.start[which] : -1,
            which < cap.n ? cap.end[which] : -1, cap.n);
    g_fail++;
  } else {
    pass();
  }
}

static void expect_stem(const char *name, const char *in, const char *want) {
  unsigned char out[128];
  int n = arabic_stem_light_utf8((const unsigned char *)in, (int)strlen(in), out,
                                 (int)sizeof out);
  if (n < 0 || (size_t)n != strlen(want) || memcmp(out, want, (size_t)n) != 0) {
    fprintf(stderr, "FAIL stem %s got (%d) %.*s want %s\n", name, n, n < 0 ? 0 : n,
            n < 0 ? "" : (char *)out, want);
    g_fail++;
  } else {
    pass();
  }
}

static void test_utf8(void) {
  uint32_t cp = 0;
  unsigned char b[4];
  unsigned char overlong[] = {0xC0, 0x80};
  unsigned char surr[] = {0xED, 0xA0, 0x80};
  unsigned char big[] = {0xF4, 0x90, 0x80, 0x80};
  unsigned char ok[] = {0xD8, 0xA7}; /* alef */
  if (arabic_utf8_decode((const unsigned char *)"A", 1, &cp) != 1 || cp != 'A')
    fail("ascii", 0);
  else pass();
  if (arabic_utf8_decode(overlong, 2, &cp) != -1) fail("overlong", 0);
  else pass();
  if (arabic_utf8_decode(surr, 3, &cp) != -1) fail("surrogate", 0);
  else pass();
  if (arabic_utf8_decode(big, 4, &cp) != -1) fail("too-big", 0);
  else pass();
  if (arabic_utf8_decode(ok, 1, &cp) != -1) fail("truncated", 0);
  else pass();
  if (arabic_utf8_decode(ok, 2, &cp) != 2 || cp != 0x0627) fail("alef", 0);
  else pass();
  if (arabic_utf8_encode(0x0627, b) != 2 || b[0] != 0xD8 || b[1] != 0xA7) fail("encode", 0);
  else pass();
  if (arabic_utf8_encode(0xD800, b) != 0) fail("encode surrogate", 0);
  else pass();
}

static void test_options(void) {
  ArabicOptions o;
  char err[64];
  arabic_options_default(&o);
  if (o.stem != ARABIC_STEM_NONE || o.hamza != 0 || o.diacritics != 1 || o.teh != 1)
    fail("defaults", 0);
  else pass();
  if (arabic_options_parse(&o, "stem light hamza 1 diacritics 0", err, 64) != ARABIC_OK)
    fail("parse", err);
  else if (o.stem != ARABIC_STEM_LIGHT || o.hamza != 1 || o.diacritics != 0)
    fail("parse values", 0);
  else pass();
  if (arabic_options_parse(&o, "stem heavy", err, 64) == ARABIC_OK) fail("bad stem", 0);
  else pass();
  if (arabic_options_parse(&o, "nope 1", err, 64) == ARABIC_OK) fail("bad key", 0);
  else pass();
  if (arabic_options_parse(&o, "diacritics", err, 64) == ARABIC_OK) fail("missing value", 0);
  else pass();
}

static void test_norm_and_stem(void) {
  expect_norm("alef", 0, "\u0623\u0625\u0622\u0671\u0627", "\u0627\u0627\u0627\u0627\u0627");
  expect_norm("alef off", "alef 0", "\u0623\u0627", "\u0623\u0627");
  expect_norm("teh", 0, "\u0645\u0643\u062A\u0628\u0629", "\u0645\u0643\u062A\u0628\u0647");
  expect_norm("teh off", "teh 0", "\u0645\u0643\u062A\u0628\u0629",
              "\u0645\u0643\u062A\u0628\u0629");
  expect_norm("maksura", 0, "\u0639\u0644\u0649", "\u0639\u0644\u064A");
  expect_norm("maksura off", "alef_maksura 0", "\u0639\u0644\u0649", "\u0639\u0644\u0649");
  expect_norm("hamza off", 0, "\u0633\u0624\u0627\u0644", "\u0633\u0624\u0627\u0644");
  expect_norm("hamza on", "hamza 1", "\u0633\u0624\u0627\u0644", "\u0633\u0648\u0627\u0644");
  expect_norm("yeh hamza", "hamza 1", "\u0626", "\u064A");
  expect_norm("persian kaf yeh", 0, "\u06A9\u062A\u0627\u0628", "\u0643\u062A\u0627\u0628");
  expect_norm("farsi yeh", 0, "\u06CC", "\u064A");
  expect_norm("persian off", "persian 0", "\u06A9", "\u06A9");
  expect_norm("digits ar", 0, "\u0661\u0662\u0663", "123");
  expect_norm("digits ext", 0, "\u06F1\u06F2\u06F3", "123");
  expect_norm("digits off", "digits 0", "\u0661", "\u0661");
  expect_norm("latin", 0, "Hello", "hello");
  expect_norm("case off", "case 0", "Hello", "Hello");
  expect_norm("latin accent default", 0, "CAF\u00C9", "cafe");
  expect_norm("latin accent kept", "latin_diacritics 0", "Caf\u00E9", "caf\u00E9");
  expect_norm("latin accent upper", "latin_diacritics 0", "CAF\u00C9", "caf\u00E9");
  expect_norm("combining acute", 0, "Cafe\u0301", "cafe");
  expect_norm("combining acute kept", "latin_diacritics 0", "Cafe\u0301", "cafe\u0301");
  expect_norm("greek", 0, "\u0391\u0398\u0397\u039D\u0391", "\u03B1\u03B8\u03B7\u03BD\u03B1");
  expect_norm("cyrillic short i", 0, "\u0419", "\u0439");
  expect_norm("tatweel", 0, "\u0643\u062A\u0640\u0640\u0627\u0628", "\u0643\u062A\u0627\u0628");
  expect_norm("tatweel off", "tatweel 0", "\u0643\u062A\u0640\u0627\u0628",
              "\u0643\u062A\u0640\u0627\u0628");
  expect_norm("harakat", 0, "\u0628\u0650\u0633\u0652\u0645\u0650", "\u0628\u0633\u0645");
  expect_norm("harakat off", "diacritics 0", "\u0628\u0650", "\u0628\u0650");
  expect_norm("dagger", 0, "\u0627\u0644\u0631\u0651\u064E\u062D\u0652\u0645\u0670\u0646",
              "\u0627\u0644\u0631\u062D\u0645\u0646");
  expect_norm("lam alef", 0, "\uFEFB", "\u0644\u0627");
  expect_norm("lam alef madda", 0, "\uFEF5", "\u0644\u0627");
  expect_norm("lam alef madda raw", "alef 0", "\uFEF5", "\u0644\u0622");
  expect_norm("allah", 0, "\uFDF2", "\u0627\u0644\u0644\u0647");
  expect_norm("pres off", "presentation 0", "\uFEFB", "\uFEFB");
  expect_norm("space kept", 0, "\u0625\u0644\u0649 \u0627\u0644\u0645\u062F\u0631\u0633\u0629",
              "\u0627\u0644\u064A \u0627\u0644\u0645\u062F\u0631\u0633\u0647");
  expect_norm("zwj dropped", 0, "\u0643\u200D\u062A", "\u0643\u062A");
  expect_norm("alm dropped", 0, "\u0643\u062A\u061C\u0627\u0628", "\u0643\u062A\u0627\u0628");
  expect_norm("invalid copied", 0, "A\xFF" "B", "a\xFF" "b");

  expect_stem("kitab", "\u0627\u0644\u0643\u062A\u0627\u0628", "\u0643\u062A\u0627\u0628");
  expect_stem("walkitab", "\u0648\u0627\u0644\u0643\u062A\u0627\u0628", "\u0643\u062A\u0627\u0628");
  expect_stem("biqalam", "\u0628\u0627\u0644\u0642\u0644\u0645", "\u0642\u0644\u0645");
  expect_stem("teachers", "\u0644\u0644\u0645\u0639\u0644\u0645\u064A\u0646", "\u0645\u0639\u0644\u0645");
  expect_stem("libraries", "\u0627\u0644\u0645\u0643\u062A\u0628\u0627\u062A", "\u0645\u0643\u062A\u0628");
  expect_stem("madrasa ha", "\u0645\u062F\u0631\u0633\u062A\u0647\u0627", "\u0645\u062F\u0631\u0633\u062A");
  expect_stem("mualimun", "\u0627\u0644\u0645\u0639\u0644\u0645\u0648\u0646", "\u0645\u0639\u0644\u0645");
  expect_stem("jamia", "\u0627\u0644\u062C\u0627\u0645\u0639\u064A\u0629", "\u062C\u0627\u0645\u0639");
  expect_stem("falastini", "\u0641\u0644\u0633\u0637\u064A\u0646\u064A", "\u0641\u0644\u0633\u0637\u064A\u0646");
  expect_stem("walad", "\u0648\u0644\u062F", "\u0648\u0644\u062F");
  expect_stem("al", "\u0627\u0644", "\u0627\u0644");
  expect_stem("kutub", "\u0643\u062A\u0628", "\u0643\u062A\u0628");
  expect_stem("latin", "hello", "hello");
  expect_stem("empty-guard", "\u064A", "\u064A");

  expect_tokens("words", 0, "Hello \u0643\u062A\u0627\u0628", 0, "hello|\u0643\u062A\u0627\u0628");
  expect_tokens("punct", 0,
                "\u0642\u0627\u0644: \u00AB\u0645\u0631\u062D\u0628\u0627\u00BB\u060C \u062B\u0645.", 0,
                "\u0642\u0627\u0644|\u0645\u0631\u062D\u0628\u0627|\u062B\u0645");
  expect_tokens("bism", 0, "\u0628\u0650\u0633\u0652\u0645\u0650 \u0627\u0644\u0644\u0651\u064E\u0647\u0650", 0,
                "\u0628\u0633\u0645|\u0627\u0644\u0644\u0647");
  expect_tokens("stem school", "stem light",
                "\u0627\u0644\u0645\u062F\u0631\u0633\u0629 \u0648\u0627\u0644\u0645\u062F\u0631\u0633\u0648\u0646", 0,
                "\u0645\u062F\u0631\u0633|\u0645\u062F\u0631\u0633");
  expect_tokens("stem prefix", "stem light", "\u0627\u0644\u0645\u062F\u0631\u0633\u0629",
                ARABIC_TOKENIZE_PREFIX, "\u0627\u0644\u0645\u062F\u0631\u0633\u0647");
  /* PREFIX skips stemming on the last token only. */
  expect_tokens("stem prefix last only", "stem light",
                "\u0627\u0644\u0643\u062A\u0627\u0628 \u0627\u0644\u0645\u062F\u0631\u0633\u0629",
                ARABIC_TOKENIZE_PREFIX, "\u0643\u062A\u0627\u0628|\u0627\u0644\u0645\u062F\u0631\u0633\u0647");
  expect_tokens("query flag", 0, "\u0625\u0644\u0649", ARABIC_TOKENIZE_QUERY, "\u0627\u0644\u064A");
  expect_tokens("document flag", 0, "\u0625\u0644\u0649", ARABIC_TOKENIZE_DOCUMENT,
                "\u0627\u0644\u064A");
  expect_tokens("overstem", "stem light", "\u0648\u0627\u0644\u062F\u064A\u0646", 0, "\u062F\u064A\u0646");
  expect_tokens("ala", "stem light", "\u0639\u0644\u0649", 0, "\u0639\u0644");
  expect_tokens("other scripts", 0,
                "\u041C\u043E\u0441\u043A\u0432\u0430 \u05E9\u05DC\u05D5\u05DD \u4E2D\u6587 "
                "\u0939\u093F\u0928\u094D\u0926\u0940",
                0,
                "\u043C\u043E\u0441\u043A\u0432\u0430|\u05E9\u05DC\u05D5\u05DD|\u4E2D\u6587|"
                "\u0939\u093F\u0928\u094D\u0926\u0940");
  expect_tokens("waw before latin", 0, "\u0648Microsoft", 0, "\u0648|microsoft");
  expect_tokens("lam tatweel latin", 0, "\u0644\u0640API", 0, "\u0644|api");
  expect_tokens("latin then arabic", 0, "SQLite\u0647", 0, "sqlite|\u0647");
  expect_tokens("digits neutral", 0, "\u0639\u0627\u06452026 H1N1", 0,
                "\u0639\u0627\u06452026|h1n1");
  expect_span("script split offsets", "\u0648Microsoft", 1, 2, 11, "microsoft");
  expect_tokens("zwj one token", 0, "\u0643\u200D\u062A\u0627\u0628", 0, "\u0643\u062A\u0627\u0628");
  expect_tokens("alm one token", 0, "\u0643\u062A\u061C\u0627\u0628", 0, "\u0643\u062A\u0627\u0628");
  expect_span("alm offset", "\u0643\u062A\u061C\u0627\u0628", 0, 0, 10, "\u0643\u062A\u0627\u0628");
  expect_tokens("only marks", 0, "\u064E\u0650\u0640", 0, "");
  expect_tokens("invalid splits", 0, "\u0643\u062A\xFF\u0627\u0628", 0,
                "\u0643\u062A|\u0627\u0628");
  {
    unsigned char raw[4] = {'A', 0x80, 'B', 0};
    ArabicOptions o;
    Cap cap;
    arabic_options_default(&o);
    memset(&cap, 0, sizeof cap);
    if (arabic_tokenize(&o, raw, 3, 0, capture, &cap) != ARABIC_OK || cap.n != 2 ||
        strcmp(cap.text[0], "a") != 0 || strcmp(cap.text[1], "b") != 0 ||
        cap.end[0] != 1) {
      fail("continuation byte", 0);
    } else {
      pass();
    }
  }

  /* "ab كتاب" : 3 ASCII bytes, then 8 bytes of كتاب. */
  expect_span("offsets", "ab \u0643\u062A\u0627\u0628", 0, 0, 2, "ab");
  expect_span("offsets", "ab \u0643\u062A\u0627\u0628", 1, 3, 11, "\u0643\u062A\u0627\u0628");
  /* كِتاب : kaf, kasra, then tab. kasra is inside the span. */
  expect_span("diacritic offset", "\u0643\u0650\u062A\u0627\u0628", 0, 0, 10, "\u0643\u062A\u0627\u0628");
}

static uint32_t xorshift(uint32_t *s) {
  uint32_t x = *s;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *s = x ? x : 0xA5A5A5A5u;
  return *s;
}

static void test_fuzz_smoke(void) {
  uint32_t state = 0xC0FFEEu;
  int i;
  char err[128];
  for (i = 0; i < 2000; i++) {
    unsigned char buf[128];
    int n = (int)(xorshift(&state) % 80);
    int j;
    ArabicOptions o;
    arabic_options_default(&o);
    o.stem = (xorshift(&state) & 1) ? ARABIC_STEM_LIGHT : ARABIC_STEM_NONE;
    o.diacritics = (int)(xorshift(&state) & 1);
    o.hamza = (int)(xorshift(&state) & 1);
    o.latin_diacritics = (int)(xorshift(&state) & 1);
    o.presentation = (int)(xorshift(&state) & 1);
    for (j = 0; j < n; j++) buf[j] = (unsigned char)(xorshift(&state) & 0xFF);
    if (arabic_check(buf, n, &o, (i & 4) ? ARABIC_TOKENIZE_PREFIX : 0, err, 128) != 0) {
      fail("fuzz", err);
      return;
    }
  }
  pass();
}

int main(void) {
  test_utf8();
  test_options();
  test_norm_and_stem();
  test_fuzz_smoke();
  printf("test_core: %d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
