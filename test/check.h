#ifndef ARABIC_CHECK_H
#define ARABIC_CHECK_H

#include "arabic.h"

int arabic_check(const unsigned char *s, int n, const ArabicOptions *opt,
                 int flags, char *err, int nerr);

#endif
