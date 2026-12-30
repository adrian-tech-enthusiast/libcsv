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
 * @file refusal.c
 * @brief Say why a text is refused, and on which line. Every reason of the library fits into
 *   CSV_REASON_SIZE. Only one that a program wrote can be too long.
 */

#include <stdint.h>
#include <stdio.h>
#include <strutils.h>
#include "refusal.h"

_Static_assert(SIZE_MAX <= UINT64_MAX, "libcsv needs a size_t of at most 64 bits: each reason has room for numbers of 20 digits");

/**
 * What is wrong, for each kind of a refusal but CSV_REFUSAL_TOO_LARGE, whose sentence has a
 * number in it.
 */
static const char *const descriptions[] = {
  [CSV_REFUSAL_ZERO_BYTE] = "it holds a zero byte",
  [CSV_REFUSAL_OPEN_QUOTE] = "the quote that opens here never closes",
  [CSV_REFUSAL_TEXT_AFTER_QUOTE] = "there is text after a closing quote",
  [CSV_REFUSAL_LONE_CR] = "a CR has no LF after it",
  [CSV_REFUSAL_NO_MEMORY] = "there is no memory left for the record",
  [CSV_REFUSAL_SECOND_RECORD] = "there is text after the record",
  [CSV_REFUSAL_READ_ERROR] = "the file can't be read",
};

/** {@inheritdoc} */
void csv_internal_refusal_write(const struct csv_refusal *refusal, char reason[CSV_REASON_SIZE]) {
  if (refusal->kind == CSV_REFUSAL_TOO_LARGE) {
    // It fits, with two numbers of 20 digits.
    (void)snprintf(reason, CSV_REASON_SIZE, "line %zu: the record that starts here is larger than %zu bytes", refusal->line_number, refusal->max_record_size);
    return;
  }
  csv_internal_refusal_write_line(refusal->line_number, descriptions[refusal->kind], reason);
}

/** {@inheritdoc} */
void csv_internal_refusal_write_line(size_t line_number, const char *text, char reason[CSV_REASON_SIZE]) {
  int length = snprintf(reason, CSV_REASON_SIZE, "line %zu: %s", line_number, text);
  (void)st_end_cut_text(reason, CSV_REASON_SIZE, length); // A reason that was cut still says enough.
}

/** {@inheritdoc} */
void csv_internal_refusal_copy(const char *text, char reason[CSV_REASON_SIZE]) {
  // It fits: the text was in such a room before, or is a short one of the library.
  (void)snprintf(reason, CSV_REASON_SIZE, "%s", text);
}
