#include "check.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint32_t mix(uint32_t x) {
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return x ? x : 1u;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  ArabicOptions opt;
  char err[96];
  size_t n = size;
  if (n > 65536) n = 65536;
  arabic_options_default(&opt);
  if (n > 0) {
    unsigned char flags = data[0];
    opt.stem = (flags & 1) ? ARABIC_STEM_LIGHT : ARABIC_STEM_NONE;
    opt.diacritics = (flags >> 1) & 1;
    opt.tatweel = (flags >> 2) & 1;
    opt.alef = (flags >> 3) & 1;
    opt.teh = (flags >> 4) & 1;
    opt.hamza = (flags >> 5) & 1;
    opt.persian = (flags >> 6) & 1;
    opt.presentation = (flags >> 7) & 1;
    data++;
    n--;
  }
  if (arabic_check(data, (int)n, &opt, ARABIC_TOKENIZE_PREFIX, err, (int)sizeof err) != 0) {
    fprintf(stderr, "fuzz invariant: %s\n", err);
    abort();
  }
  return 0;
}

#ifndef LIBFUZZER
int main(int argc, char **argv) {
  int seconds = 15;
  uint32_t state;
  time_t start;
  unsigned long n = 0;
  unsigned char buf[256];
  if (argc > 1) seconds = atoi(argv[1]);
  if (seconds < 1) seconds = 1;
  state = (uint32_t)time(0) ^ 0x41524142u;
  start = time(0);
  do {
    int len = (int)(mix(state) % (sizeof buf));
    int i;
    state = mix(state);
    for (i = 0; i < len; i++) {
      state = mix(state);
      buf[i] = (unsigned char)state;
    }
    LLVMFuzzerTestOneInput(buf, (size_t)len);
    n++;
  } while ((int)(time(0) - start) < seconds);
  printf("fuzz harness: %lu inputs in %d seconds\n", n, seconds);
  return 0;
}
#endif
