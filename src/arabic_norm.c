#include "arabic_internal.h"
#include "arabic_tables.h"

static const ArabicOptions *fallback(const ArabicOptions *opt, ArabicOptions *tmp) {
  if (opt) return opt;
  arabic_options_default(tmp);
  return tmp;
}

static const ArabicPres *pres_find(uint32_t cp) {
  int lo = 0;
  int hi = ARABIC_PRES_COUNT - 1;
  while (lo <= hi) {
    int mid = lo + ((hi - lo) / 2);
    uint32_t v = arabic_pres[mid].cp;
    if (v == cp) return &arabic_pres[mid];
    if (v < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return 0;
}

static const ArabicFold *fold_find(uint32_t cp) {
  int lo = 0;
  int hi = ARABIC_FOLD_COUNT - 1;
  while (lo <= hi) {
    int mid = lo + ((hi - lo) / 2);
    uint32_t v = arabic_fold[mid].cp;
    if (v == cp) return &arabic_fold[mid];
    if (v < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return 0;
}

static int word_class(uint32_t cp) {
  int lo = 0;
  int hi = ARABIC_WORD_COUNT - 1;
  while (lo <= hi) {
    int mid = lo + ((hi - lo) / 2);
    if (cp < arabic_word[mid].lo) hi = mid - 1;
    else if (cp > arabic_word[mid].hi) lo = mid + 1;
    else return arabic_word[mid].cls;
  }
  return ARABIC_CLASS_SEP;
}

static int in_range(uint32_t cp, uint32_t a, uint32_t b) {
  return cp >= a && cp <= b;
}

int arabic_is_arabic_letter(uint32_t cp) {
  /* Kept in sync with ARABIC_LETTER_RANGES in tools/gen_tables.py.
     Tatweel and Quranic small-letters are category L in Unicode but are
     not word characters; see arabic_is_tatweel / arabic_is_arabic_mark. */
  if (in_range(cp, 0x0620, 0x063F)) return 1;
  if (in_range(cp, 0x0641, 0x064A)) return 1;
  if (in_range(cp, 0x066E, 0x066F)) return 1;
  if (in_range(cp, 0x0671, 0x06D3)) return 1;
  if (cp == 0x06D5) return 1;
  if (in_range(cp, 0x06EE, 0x06EF)) return 1;
  if (in_range(cp, 0x06FA, 0x06FC)) return 1;
  if (cp == 0x06FF) return 1;
  if (in_range(cp, 0x0750, 0x077F)) return 1;
  if (in_range(cp, 0x0870, 0x0882)) return 1;
  if (cp == 0x0886) return 1;
  if (in_range(cp, 0x0889, 0x088D)) return 1;
  if (cp == 0x088F) return 1;
  if (in_range(cp, 0x08A0, 0x08C8)) return 1;
  if (in_range(cp, 0x10EC2, 0x10EC4)) return 1;
  if (in_range(cp, 0x10EC6, 0x10EC7)) return 1;
  if (in_range(cp, 0x10ED9, 0x10EEE)) return 1;
  return 0;
}

static int arabic_is_tatweel(uint32_t cp) {
  if (cp == 0x0640) return 1;
  /* Extended-B tatweel with an overstruck mark. Stripped with tatweel,
     not indexed as a letter. */
  if (cp == 0x0883 || cp == 0x0884 || cp == 0x0885) return 1;
  return 0;
}

static int arabic_is_arabic_mark(uint32_t cp) {
  if (in_range(cp, 0x0610, 0x061A)) return 1;
  if (in_range(cp, 0x064B, 0x065F)) return 1;
  if (cp == 0x0670) return 1; /* superscript alef */
  if (in_range(cp, 0x06D6, 0x06DC)) return 1;
  if (cp == 0x06DF) return 1;
  if (in_range(cp, 0x06E0, 0x06E8)) return 1;
  if (in_range(cp, 0x06EA, 0x06ED)) return 1;
  /* U+06DD end of ayah, U+06DE rub el hizb and U+06E9 sajdah are symbols,
     not harakat, so they stay separators. */
  if (cp == 0x0887 || cp == 0x0888 || cp == 0x088E) return 1;
  if (in_range(cp, 0x0897, 0x089F)) return 1;
  if (cp == 0x08C9) return 1;
  if (in_range(cp, 0x08CA, 0x08E1)) return 1;
  if (in_range(cp, 0x08E3, 0x08FF)) return 1; /* skip U+08E2, a format char */
  if (cp == 0x10EC5) return 1;
  if (in_range(cp, 0x10EC9, 0x10ECA)) return 1;
  if (in_range(cp, 0x10ECB, 0x10ECF)) return 1;
  if (in_range(cp, 0x10EF0, 0x10EFF)) return 1;
  return 0;
}

static int arabic_is_latin_mark(uint32_t cp) {
  if (in_range(cp, 0x0300, 0x036F)) return 1;
  if (in_range(cp, 0x1AB0, 0x1AFF)) return 1;
  if (in_range(cp, 0x1DC0, 0x1DFF)) return 1;
  return 0;
}

static int arabic_is_ignore(uint32_t cp) {
  /* Joiners must not split a word, and bidi controls must not become tokens.
     U+061C is the Arabic letter mark, the one Bidi_Control character that
     sits in the Arabic block. */
  if (cp == 0x061C) return 1;
  if (cp == 0x200C || cp == 0x200D) return 1;
  if (cp == 0x200E || cp == 0x200F) return 1;
  if (in_range(cp, 0x202A, 0x202E)) return 1;
  if (in_range(cp, 0x2066, 0x2069)) return 1;
  if (cp == 0x2060 || cp == 0xFEFF) return 1;
  return 0;
}

static int arabic_is_digit(uint32_t cp) {
  if (in_range(cp, '0', '9')) return 1;
  if (in_range(cp, 0x0660, 0x0669)) return 1;
  if (in_range(cp, 0x06F0, 0x06F9)) return 1;
  return 0;
}

int arabic_class(uint32_t cp) {
  const ArabicPres *p;
  if (cp < 0x80) {
    if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || arabic_is_digit(cp))
      return ARABIC_CLASS_BASE;
    return ARABIC_CLASS_SEP;
  }
  if (arabic_is_ignore(cp)) return ARABIC_CLASS_IGNORE;
  if (arabic_is_tatweel(cp)) return ARABIC_CLASS_TATWEEL;
  if (arabic_is_arabic_mark(cp) || arabic_is_latin_mark(cp)) return ARABIC_CLASS_MARK;
  if (arabic_is_digit(cp) || arabic_is_arabic_letter(cp)) return ARABIC_CLASS_BASE;
  p = pres_find(cp);
  if (p) return p->token ? ARABIC_CLASS_BASE : ARABIC_CLASS_MARK;
  return word_class(cp);
}

int arabic_script(uint32_t cp) {
  if (arabic_is_digit(cp)) return ARABIC_SCRIPT_NEUTRAL;
  if (arabic_is_arabic_letter(cp)) return ARABIC_SCRIPT_ARABIC;
  if (in_range(cp, 0xFB50, 0xFDFF) || in_range(cp, 0xFE70, 0xFEFE)) return ARABIC_SCRIPT_ARABIC;
  return ARABIC_SCRIPT_OTHER;
}

static uint32_t fold_persian(uint32_t cp) {
  switch (cp) {
    case 0x06CC: /* FARSI YEH */
    case 0x06CD: /* YEH WITH TAIL */
    case 0x06D0: /* YEH WITH SMALL V */
    case 0x06D2: /* YEH BARREE */
    case 0x06D3: /* YEH BARREE WITH HAMZA */
      return 0x064A;
    case 0x06A9: /* KEHEH */
    case 0x06AA: /* SWASH KAF */
    case 0x06AB: /* KAF WITH RING */
    case 0x06AC: /* KAF WITH DOT ABOVE */
      return 0x0643;
    case 0x06C1: /* HEH GOAL */
    case 0x06C2: /* HEH GOAL WITH HAMZA */
    case 0x06BE: /* HEH DOACHASHMEE */
    case 0x06C0: /* HEH WITH YEH ABOVE */
    case 0x06C3: /* TEH MARBUTA GOAL */
      return 0x0647;
    case 0x06BA: /* NOON GHUNNA */
    case 0x06BB: /* RNOON */
    case 0x06BC: /* NOON WITH RING */
      return 0x0646;
    default:
      return cp;
  }
}

static uint32_t fold_cp(const ArabicOptions *opt, uint32_t cp) {
  if (opt->digits) {
    if (in_range(cp, 0x0660, 0x0669)) return (uint32_t)('0' + (cp - 0x0660));
    if (in_range(cp, 0x06F0, 0x06F9)) return (uint32_t)('0' + (cp - 0x06F0));
  }
  if (opt->persian) cp = fold_persian(cp);
  if (opt->alef) {
    if (cp == 0x0622 || cp == 0x0623 || cp == 0x0625 || cp == 0x0671) cp = 0x0627;
  }
  if (opt->teh && cp == 0x0629) cp = 0x0647;
  if (opt->alef_maksura && cp == 0x0649) cp = 0x064A;
  if (opt->hamza) {
    if (cp == 0x0624) cp = 0x0648;
    if (cp == 0x0626) cp = 0x064A;
  }
  if (cp >= 'A' && cp <= 'Z') {
    if (opt->case_fold) cp = (uint32_t)(cp - 'A' + 'a');
  } else if (cp >= 0x80 && (opt->case_fold || opt->latin_diacritics)) {
    /* base is stored lowercase, so stripping a Latin accent also lowercases
       that letter even when case is 0. */
    const ArabicFold *f = fold_find(cp);
    if (f) {
      if (opt->latin_diacritics && f->base != f->lower) cp = f->base;
      else if (opt->case_fold) cp = f->lower;
    }
  }
  return cp;
}

static int drop_cp(const ArabicOptions *opt, uint32_t cp) {
  if (arabic_is_ignore(cp)) return 1;
  if (opt->tatweel && arabic_is_tatweel(cp)) return 1;
  if (opt->diacritics && arabic_is_arabic_mark(cp)) return 1;
  if (opt->latin_diacritics && arabic_is_latin_mark(cp)) return 1;
  return 0;
}

static int emit_folded(const ArabicOptions *opt, uint32_t cp, ArabicBuf *out) {
  unsigned char tmp[4];
  int n;
  if (drop_cp(opt, cp)) return ARABIC_OK;
  cp = fold_cp(opt, cp);
  if (drop_cp(opt, cp)) return ARABIC_OK;
  n = arabic_utf8_encode(cp, tmp);
  if (n <= 0) return ARABIC_OK;
  return arabic_buf_append(out, tmp, n);
}

int arabic_emit_cp(const ArabicOptions *opt, uint32_t cp, ArabicBuf *out) {
  ArabicOptions tmp;
  const ArabicPres *p;
  int i;
  opt = fallback(opt, &tmp);
  if (!out) return ARABIC_BADARG;
  if (opt->presentation) {
    p = pres_find(cp);
    if (p) {
      for (i = 0; i < (int)p->n; i++) {
        int rc = emit_folded(opt, p->out[i], out);
        if (rc != ARABIC_OK) return rc;
      }
      return ARABIC_OK;
    }
  } else if (opt->diacritics) {
    p = pres_find(cp);
    if (p && !p->token) return ARABIC_OK;
  }
  return emit_folded(opt, cp, out);
}

int arabic_normalize(const ArabicOptions *opt, const unsigned char *in, int nIn,
                     ArabicBuf *out) {
  ArabicOptions tmp;
  int i = 0;
  opt = fallback(opt, &tmp);
  if (!out || nIn < 0 || (nIn > 0 && !in)) return ARABIC_BADARG;
  while (i < nIn) {
    uint32_t cp = 0;
    int len = arabic_utf8_decode(in + i, nIn - i, &cp);
    int cls, rc;
    if (len < 0) {
      rc = arabic_buf_append(out, in + i, 1);
      if (rc != ARABIC_OK) return rc;
      i += 1;
      continue;
    }
    cls = arabic_class(cp);
    if (cls == ARABIC_CLASS_SEP) {
      rc = arabic_buf_append(out, in + i, len);
      if (rc != ARABIC_OK) return rc;
    } else if (cls != ARABIC_CLASS_IGNORE) {
      rc = arabic_emit_cp(opt, cp, out);
      if (rc != ARABIC_OK) return rc;
    }
    i += len;
  }
  return ARABIC_OK;
}
