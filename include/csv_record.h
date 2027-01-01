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
 * @file csv_record.h
 * @brief One record of a CSV text: its fields, the limit for its size, and how one is read from a
 *   text.
 */

#ifndef CSV_RECORD_H
#define CSV_RECORD_H

#include <stddef.h>
#include <stdint.h>
#include "csv_format.h"
#include "csv_status_codes.h"

/**
 * The limit that takes a record of every size. A limit of 0 is refused, so this name has to be
 * written. Then one quote that is missing makes the rest of the file one field in memory.
 */
#define CSV_NO_LIMIT SIZE_MAX

/**
 * The limit of a table that names none: 1 MiB for a record.
 */
#define CSV_DEFAULT_RECORD_SIZE ((size_t)1 << 20)

/**
 * One record: the fields of one row.
 *
 * An empty line is a record with no fields, and its fields and lengths may be NULL. For the
 * grammar in RFC 4180, section 2, it would be one empty field.
 *
 * A program only reads it. The library owns the memory of the fields.
 */
struct csv_record {

  /**
   * The fields, field_count of them. Each one ends in a zero byte, and holds none inside.
   *
   * @var const char *const *fields.
   */
  const char *const *fields;

  /**
   * The length of each field, its zero byte not counted.
   *
   * @var const size_t *lengths.
   */
  const size_t *lengths;

  /**
   * The number of fields.
   *
   * @var size_t field_count.
   */
  size_t field_count;

  /**
   * The line that the record starts on, from 1. Lines are counted by their LF, also by one inside
   * a quoted field. A CR alone in a quoted field is no line.
   *
   * @var size_t line_number.
   */
  size_t line_number;
};

/**
 * Read one record from a text.
 *
 * The rules are those of csv_read_record(), and a byte-order mark at the start is dropped too.
 * The text holds one record: any text after it is refused. An empty text is an empty line.
 *
 * @param const char *text
 *   The text. It needs no zero byte at its end.
 * @param size_t length
 *   The length of the text.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 * @param struct csv_record **record_out
 *   Receives the record, which the caller frees with csv_record_destroy(). It receives NULL when
 *   the answer isn't CSV_OK.
 * @param struct csv_error *error
 *   Receives the line and the reason of a refusal. It may be NULL.
 *
 * @return enum csv_status
 *   CSV_OK for a record. CSV_WRONG_FORM when the text breaks a rule or holds more than one record.
 *   CSV_NO_MEMORY, and CSV_BAD_ARGUMENT for a text or a record_out that is NULL and for a format
 *   that is refused.
 */
enum csv_status csv_parse_record(const char *text, size_t length, const struct csv_format *format, struct csv_record **record_out, struct csv_error *error);

/**
 * Free a record that csv_parse_record() gave, and set the caller's pointer to NULL.
 *
 * A record from csv_read_record() is the reader's, and isn't freed here.
 *
 * @param struct csv_record **record
 *   The address of the pointer to the record. NULL is allowed, and so is a pointer that is NULL:
 *   nothing happens then.
 */
void csv_record_destroy(struct csv_record **record);

#endif // CSV_RECORD_H
