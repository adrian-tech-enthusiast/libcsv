/*
  +----------------------------------------------------------------------+
  | Copyright 2026 Adrián Morelos                                        |
  +----------------------------------------------------------------------+
  | This source file is subject to the Apache License 2.0 that is        |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at                                        |
  | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
  |                                                                      |
  | SPDX-License-Identifier: Apache-2.0                                  |
  +----------------------------------------------------------------------+
  | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
  +----------------------------------------------------------------------+
*/

/**
 * @file format.c
 * @brief Which two characters a CSV text may use.
 */

#include <limits.h>
#include "format.h"

_Static_assert(CHAR_BIT == 8, "libcsv needs bytes of 8 bits: a byte above 127 is a part of a character");

/**
 * The last ASCII character. In UTF-8 a byte above it is only a part of a
 * character.
 */
#define LAST_ASCII_CHARACTER 127

/**
 * The format of a caller that gives none: the one of RFC 4180, section 2, rules 4
 * and 5.
 */
static const struct csv_format default_format = {.delimiter = ',', .quote = '"'};

/**
 * Tell whether a character can be a delimiter or a quote.
 *
 * @param char character
 *   The character.
 *
 * @return int
 *   1 when it can; otherwise 0.
 */
static int is_format_character(char character) {
  if (character == '\0' || character == '\r' || character == '\n') {
    return 0;
  }

  // A char may be signed, and a byte above 127 is then a negative number.
  unsigned char byte = (unsigned char)character;
  return byte <= LAST_ASCII_CHARACTER;
}

/**
 * Tell whether a parser can tell the two characters of a format from each other and
 * from a line break.
 *
 * @param const struct csv_format *format
 *   The format.
 *
 * @return int
 *   1 when it can; otherwise 0.
 */
static int format_is_valid(const struct csv_format *format) {
  if (!is_format_character(format->delimiter) || !is_format_character(format->quote)) {
    return 0;
  }

  // A quote that is the delimiter too could mean either.
  return format->delimiter != format->quote;
}

/** {@inheritdoc} */
int csv_internal_format_check(const struct csv_format *format, struct csv_format *checked_format) {
  if (format == NULL) {
    *checked_format = default_format;
    return 0;
  }
  if (!format_is_valid(format)) {
    return 1;
  }
  *checked_format = *format;
  return 0;
}
