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
 * @file text_cases.h
 * @brief A table of CSV texts with their records, and the description of a record.
 */

#ifndef TEXT_CASES_H
#define TEXT_CASES_H

#include <stdbool.h>
#include <stddef.h>
#include "../include/csv.h"

/**
 * The room for the description of a text's records: more than any test needs.
 */
#define MAX_DESCRIPTION_LENGTH 256

/**
 * The room for a text of these tests.
 */
#define MAX_TEXT_LENGTH 64

/**
 * A CSV text, and what a reader finds in it.
 */
struct text_case {

  /**
   * What the text shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The delimiter and the quote, or NULL.
   *
   * @var const struct csv_format *format.
   */
  const struct csv_format *format;

  /**
   * The text. A @ stands for a zero byte.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * The number of records before the end or the refusal.
   *
   * @var size_t record_count.
   */
  size_t record_count;

  /**
   * The records, as describe_record() writes them.
   *
   * @var const char *expected.
   */
  const char *expected;

  /**
   * The reason of the refusal with its line, as csv_error_text() writes it; empty when the text
   * is read to its end.
   *
   * @var const char *error.
   */
  const char *error;
};

/**
 * Records in a form that a test can compare: "1[a][b] 2[c]" is a record of two
 * fields on line 1, and one of a single field on line 2.
 */
struct description {

  /**
   * The text, which ends in a zero byte.
   *
   * @var char text[MAX_DESCRIPTION_LENGTH].
   */
  char text[MAX_DESCRIPTION_LENGTH];

  /**
   * The number of bytes used.
   *
   * @var size_t length.
   */
  size_t length;
};

/**
 * The texts, which hold every rule of the format.
 */
extern const struct text_case text_cases[];

/**
 * The number of texts.
 */
extern const size_t text_case_count;

/**
 * A table for the tests that damage it: a header, quoted fields, a doubled quote, a comma
 * and a line end inside quotes, an empty field, and lines that end with a CRLF and an LF.
 */
extern const char damaged_table[];

/**
 * The length of the table: 68 bytes, and each gives about ten damaged copies.
 */
extern const size_t damaged_table_length;

/**
 * Copy the text of a case, with its zero bytes in place.
 *
 * @param const char *text
 *   The text, where a @ stands for a zero byte.
 * @param char *copy
 *   Receives the bytes.
 * @param size_t size
 *   The number of bytes that fit there.
 *
 * @return size_t
 *   The number of bytes of the whole text. When it is above size, the copy lacks the rest, and
 *   the caller can't use it.
 */
size_t copy_case_text(const char *text, char *copy, size_t size);

/**
 * Start an empty description.
 *
 * @param struct description *description
 *   The description.
 */
void start_description(struct description *description);

/**
 * Add a record to a description. A field that doesn't end in a zero byte is
 * marked with a !.
 *
 * @param struct description *description
 *   The description.
 * @param const struct csv_record *record
 *   The record.
 */
void describe_record(struct description *description, const struct csv_record *record);

/**
 * Compare two descriptions.
 *
 * @param const struct description *first
 *   A description.
 * @param const struct description *second
 *   Another one.
 *
 * @return bool
 *   True when they say the same. A full one may lack records, so it is the same as none.
 */
bool is_same_description(const struct description *first, const struct description *second);

#endif // TEXT_CASES_H
