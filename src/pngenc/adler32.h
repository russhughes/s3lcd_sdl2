/* adler32.h -- function prototypes for Adler-32 checksum computation
 * Copyright (C) 1995-2011, 2016 Mark Adler
 * For conditions of distribution and use, see copyright notice in zlib.h
 */

#ifndef ADLER32_H
#define ADLER32_H

#include "zutil.h"

uLong ZEXPORT adler32_z OF((uLong adler, const Bytef *buf, z_size_t len));
uLong ZEXPORT adler32 OF((uLong adler, const Bytef *buf, uInt len));
uLong ZEXPORT adler32_combine OF((uLong adler1, uLong adler2, z_off_t len2));
uLong ZEXPORT adler32_combine64 OF((uLong adler1, uLong adler2, z_off64_t len2));

#endif /* ADLER32_H */
