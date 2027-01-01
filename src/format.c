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
#include <stdbool.h>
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
 * @return bool
 *   True when it can.
 */
static bool can_shape_text(char character) {
  if (character == '\0' || character == '\r' || character == '\n') {
    return false;
  }

  // A char may be signed, and a byte above 127 is then a negative number.
  unsigned char byte = (unsigned char)character;
  return byte <= LAST_ASCII_CHARACTER;
}

/** {@inheritdoc} */
enum csv_status csv_check_format(const struct csv_format *format) {
  if (format == NULL) {
    return CSV_OK;
  }
  if (!can_shape_text(format->delimiter) || !can_shape_text(format->quote)) {
    return CSV_BAD_ARGUMENT;
  }

  // A quote that is the delimiter too could mean either.
  return (format->delimiter == format->quote) ? CSV_BAD_ARGUMENT : CSV_OK;
}

/** {@inheritdoc} */
struct csv_format csv_internal_choose_format(const struct csv_format *format) {
  return (format == NULL) ? default_format : *format;
}
