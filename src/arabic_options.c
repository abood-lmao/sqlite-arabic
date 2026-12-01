#include "arabic.h"

#include <stdio.h>
#include <string.h>

const char *arabic_version(void) { return ARABIC_VERSION; }

void arabic_options_default(ArabicOptions *opt) {
  if (!opt) return;
  /* Search defaults: fold the orthographic variants that make the same
     word miss, and leave stemming off because Light10 also merges
     unrelated words (الله -> له, على -> عل, سكان -> سك). */
  opt->diacritics = 1;
  opt->tatweel = 1;
  opt->alef = 1;
  opt->teh = 1;
  opt->alef_maksura = 1;
  opt->hamza = 0;
  opt->persian = 1;
  opt->digits = 1;
  opt->case_fold = 1;
  /* Same as unicode61's remove_diacritics default, so Latin text does not
     lose matches when a table switches tokenizers. */
  opt->latin_diacritics = 1;
  opt->presentation = 1;
  opt->stem = ARABIC_STEM_NONE;
}

static void set_err(char *err, int nerr, const char *msg) {
  int i;
  if (!err || nerr <= 0) return;
  for (i = 0; msg[i] && i + 1 < nerr; i++) err[i] = msg[i];
  err[i] = 0;
}

static int eq_tok(const char *s, int n, const char *lit) {
  int i;
  for (i = 0; lit[i]; i++) {
    char c;
    if (i >= n) return 0;
    c = s[i];
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    if (c != lit[i]) return 0;
  }
  return i == n;
}

static int parse_bool(const char *s, int n, int *out) {
  if (eq_tok(s, n, "0") || eq_tok(s, n, "off") || eq_tok(s, n, "false") ||
      eq_tok(s, n, "no")) {
    *out = 0;
    return 0;
  }
  if (eq_tok(s, n, "1") || eq_tok(s, n, "on") || eq_tok(s, n, "true") ||
      eq_tok(s, n, "yes")) {
    *out = 1;
    return 0;
  }
  return -1;
}

static int apply_pair(ArabicOptions *opt, const char *key, int nKey,
                      const char *val, int nVal, char *err, int nerr) {
  int bit = 0;
  char msg[96];
  if (eq_tok(key, nKey, "stem")) {
    if (eq_tok(val, nVal, "none")) {
      opt->stem = ARABIC_STEM_NONE;
      return ARABIC_OK;
    }
    if (eq_tok(val, nVal, "light")) {
      opt->stem = ARABIC_STEM_LIGHT;
      return ARABIC_OK;
    }
    snprintf(msg, sizeof msg, "invalid value for 'stem'");
    set_err(err, nerr, msg);
    return ARABIC_BADARG;
  }
  if (parse_bool(val, nVal, &bit) != 0) {
    set_err(err, nerr, "option value must be 0 or 1");
    return ARABIC_BADARG;
  }
  if (eq_tok(key, nKey, "diacritics")) opt->diacritics = bit;
  else if (eq_tok(key, nKey, "tatweel")) opt->tatweel = bit;
  else if (eq_tok(key, nKey, "alef")) opt->alef = bit;
  else if (eq_tok(key, nKey, "teh")) opt->teh = bit;
  else if (eq_tok(key, nKey, "alef_maksura")) opt->alef_maksura = bit;
  else if (eq_tok(key, nKey, "hamza")) opt->hamza = bit;
  else if (eq_tok(key, nKey, "persian")) opt->persian = bit;
  else if (eq_tok(key, nKey, "digits")) opt->digits = bit;
  else if (eq_tok(key, nKey, "case")) opt->case_fold = bit;
  else if (eq_tok(key, nKey, "latin_diacritics")) opt->latin_diacritics = bit;
  else if (eq_tok(key, nKey, "presentation")) opt->presentation = bit;
  else {
    snprintf(msg, sizeof msg, "unknown option");
    set_err(err, nerr, msg);
    return ARABIC_BADARG;
  }
  return ARABIC_OK;
}

int arabic_options_parse_argv(ArabicOptions *opt, int nArg,
                              const char *const *azArg,
                              char *err, int nerr) {
  int i;
  if (!opt) return ARABIC_BADARG;
  if (nArg < 0 || (nArg > 0 && !azArg)) return ARABIC_BADARG;
  if (nArg % 2 != 0) {
    set_err(err, nerr, "options must be key/value pairs");
    return ARABIC_BADARG;
  }
  for (i = 0; i < nArg; i += 2) {
    const char *k = azArg[i];
    const char *v = azArg[i + 1];
    int rc;
    if (!k || !v) return ARABIC_BADARG;
    rc = apply_pair(opt, k, (int)strlen(k), v, (int)strlen(v), err, nerr);
    if (rc != ARABIC_OK) return rc;
  }
  return ARABIC_OK;
}

static int is_ws(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

int arabic_options_parse(ArabicOptions *opt, const char *spec,
                         char *err, int nerr) {
  const char *p;
  if (!opt) return ARABIC_BADARG;
  if (!spec || !spec[0]) return ARABIC_OK;
  p = spec;
  while (*p) {
    const char *key, *val;
    int nKey, nVal, rc;
    while (is_ws(*p)) p++;
    if (!*p) break;
    key = p;
    while (*p && !is_ws(*p)) p++;
    nKey = (int)(p - key);
    while (is_ws(*p)) p++;
    if (!*p) {
      set_err(err, nerr, "option is missing a value");
      return ARABIC_BADARG;
    }
    val = p;
    while (*p && !is_ws(*p)) p++;
    nVal = (int)(p - val);
    rc = apply_pair(opt, key, nKey, val, nVal, err, nerr);
    if (rc != ARABIC_OK) return rc;
  }
  return ARABIC_OK;
}
