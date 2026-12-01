#include "arabic_internal.h"

int arabic_utf8_decode(const unsigned char *s, int n, uint32_t *cp) {
  unsigned char c0;
  if (n <= 0 || !s || !cp) return -1;
  c0 = s[0];
  if (c0 < 0x80) {
    *cp = c0;
    return 1;
  }
  /* C0 and C1 would be overlong 2-byte encodings of ASCII. */
  if (c0 < 0xC2) return -1;
  if (c0 < 0xE0) {
    if (n < 2 || (s[1] & 0xC0) != 0x80) return -1;
    *cp = ((uint32_t)(c0 & 0x1F) << 6) | (uint32_t)(s[1] & 0x3F);
    return 2;
  }
  if (c0 < 0xF0) {
    uint32_t u;
    if (n < 3) return -1;
    if ((s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80) return -1;
    if (c0 == 0xE0 && s[1] < 0xA0) return -1; /* overlong */
    if (c0 == 0xED && s[1] >= 0xA0) return -1; /* surrogate */
    u = ((uint32_t)(c0 & 0x0F) << 12) |
        ((uint32_t)(s[1] & 0x3F) << 6) |
        (uint32_t)(s[2] & 0x3F);
    *cp = u;
    return 3;
  }
  if (c0 < 0xF5) {
    uint32_t u;
    if (n < 4) return -1;
    if ((s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80 || (s[3] & 0xC0) != 0x80)
      return -1;
    if (c0 == 0xF0 && s[1] < 0x90) return -1; /* overlong */
    if (c0 == 0xF4 && s[1] >= 0x90) return -1; /* above U+10FFFF */
    u = ((uint32_t)(c0 & 0x07) << 18) |
        ((uint32_t)(s[1] & 0x3F) << 12) |
        ((uint32_t)(s[2] & 0x3F) << 6) |
        (uint32_t)(s[3] & 0x3F);
    if (u > 0x10FFFF) return -1;
    *cp = u;
    return 4;
  }
  return -1;
}

int arabic_utf8_encode(uint32_t cp, unsigned char out[4]) {
  if (!out || cp > 0x10FFFF) return 0;
  if (cp >= 0xD800 && cp <= 0xDFFF) return 0;
  if (cp < 0x80) {
    out[0] = (unsigned char)cp;
    return 1;
  }
  if (cp < 0x800) {
    out[0] = (unsigned char)(0xC0 | (cp >> 6));
    out[1] = (unsigned char)(0x80 | (cp & 0x3F));
    return 2;
  }
  if (cp < 0x10000) {
    out[0] = (unsigned char)(0xE0 | (cp >> 12));
    out[1] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F));
    out[2] = (unsigned char)(0x80 | (cp & 0x3F));
    return 3;
  }
  out[0] = (unsigned char)(0xF0 | (cp >> 18));
  out[1] = (unsigned char)(0x80 | ((cp >> 12) & 0x3F));
  out[2] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F));
  out[3] = (unsigned char)(0x80 | (cp & 0x3F));
  return 4;
}

int arabic_utf8_boundary(const unsigned char *s, int n, int i) {
  if (!s || i < 0 || i > n) return 0;
  if (i == 0 || i == n) return 1;
  return (s[i] & 0xC0) != 0x80;
}
