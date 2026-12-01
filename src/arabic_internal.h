#ifndef ARABIC_INTERNAL_H
#define ARABIC_INTERNAL_H

#include "arabic.h"

#define ARABIC_CLASS_SEP 0
#define ARABIC_CLASS_BASE 1
#define ARABIC_CLASS_MARK 2
#define ARABIC_CLASS_IGNORE 3
#define ARABIC_CLASS_TATWEEL 4

/* Returns the number of bytes consumed (1..4), or -1 if the bytes at s
   are not a valid UTF-8 scalar value. Overlong encodings and UTF-16
   surrogates are rejected. On -1 the caller advances one byte. */
int arabic_utf8_decode(const unsigned char *s, int n, uint32_t *cp);

int arabic_utf8_encode(uint32_t cp, unsigned char out[4]);

/* True when i is 0, n, or not on a UTF-8 continuation byte. */
int arabic_utf8_boundary(const unsigned char *s, int n, int i);

#define ARABIC_SCRIPT_NEUTRAL 0
#define ARABIC_SCRIPT_ARABIC 1
#define ARABIC_SCRIPT_OTHER 2

int arabic_class(uint32_t cp);
int arabic_is_arabic_letter(uint32_t cp);

/* For a code point of class BASE: digits are NEUTRAL, Arabic letters and
   presentation forms are ARABIC, everything else is OTHER. */
int arabic_script(uint32_t cp);

/* Map one code point into out. Presentation forms may expand. */
int arabic_emit_cp(const ArabicOptions *opt, uint32_t cp, ArabicBuf *out);

#endif
