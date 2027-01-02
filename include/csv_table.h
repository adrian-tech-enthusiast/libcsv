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
 * @file csv_table.h
 * @brief Read a table whose header is known, with one call and one function for a row.
 */

#ifndef CSV_TABLE_H
#define CSV_TABLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include "csv_format.h"
#include "csv_record.h"
#include "csv_status_codes.h"

/**
 * Handle one row of a table whose header is known.
 *
 * The row has exactly as many fields as the header, so the function can use them without a check.
 * The row is valid only while the function runs: the reader uses its memory again for the next
 * row, so copy what is to be kept.
 *
 * @param const struct csv_record *row
 *   The row.
 * @param struct csv_error *error
 *   The error of the table, never NULL, with an empty reason before each row. A function that
 *   refuses the row writes its sentence into the reason: csv_refuse_row() does it for a text, and
 *   str_format_text() of libstr with sizeof(error->reason) for one with numbers. The line is the
 *   table's: the function leaves it out of its sentence. A field can be shown in it as it is: each
 *   control character, such as a line break, becomes one space afterwards.
 * @param void *context
 *   The context of the table, unchanged. It may be NULL.
 *
 * @return enum csv_status
 *   CSV_OK to accept the row. Every other status refuses it: csv_read_table() stops and gives
 *   CSV_CALLBACK_FAILED, with what was written into the reason, or its own sentence when nothing
 *   was.
 */
typedef enum csv_status (*csv_visit_row_function)(const struct csv_record *row, struct csv_error *error, void *context);

/**
 * A table whose header is known, and what happens with its rows. A member that is left out is
 * NULL, 0 or false. A table of zeros is refused, because it has no columns.
 */
struct csv_table {

  /**
   * The names of the header in their order, column_count of them. NULL is refused, for the list
   * and for a name.
   *
   * @var const char *const *columns.
   */
  const char *const *columns;

  /**
   * The number of names, and of fields in each row. 0 is refused.
   *
   * @var size_t column_count.
   */
  size_t column_count;

  /**
   * Handles each row after the header. NULL is refused.
   *
   * @var csv_visit_row_function visit_row.
   */
  csv_visit_row_function visit_row;

  /**
   * Handed to visit_row as it is. It may be left out.
   *
   * @var void *context.
   */
  void *context;

  /**
   * The delimiter and the quote. It may be left out: a comma and a double quote.
   *
   * @var const struct csv_format *format.
   */
  const struct csv_format *format;

  /**
   * The most bytes a record may take, as for csv_reader_create(). It may be left out: 0 is
   * CSV_DEFAULT_RECORD_SIZE here. CSV_NO_LIMIT takes every record.
   *
   * @var size_t max_record_size.
   */
  size_t max_record_size;

  /**
   * True when the last line needs a line break too: a file without it is refused, and visit_row
   * doesn't get that line. It is for a file whose writer ends each line, as the writers of this
   * library do: without the last line break, it was cut off. It may be left out: false takes such
   * a file, as RFC 4180 does.
   *
   * @var bool needs_last_line_break.
   */
  bool needs_last_line_break;
};

/**
 * Read a table whose first record is a header with known names, and give each row to the table's
 * visit_row.
 *
 * The header must hold the names of the table in their order, and nothing else. Each row must have
 * exactly column_count fields, so an empty line is refused. Reading stops at the first refusal, and
 * nothing is printed.
 *
 * The last line needs no line break, unless the table asks for it, and visit_row isn't told that
 * it is missing. Its last field can be complete or only a beginning, as
 * csv_reader_has_open_line() says.
 *
 * @param FILE *stream
 *   The file, as for csv_reader_create(). The caller opens and closes it, and doesn't read from it
 *   while the table is being read.
 * @param const struct csv_table *table
 *   The table.
 * @param struct csv_error *error
 *   Receives the line and the reason of a refusal: the reader's own, a header or a row that is
 *   wrong, or what visit_row wrote. A wrong name in the header stands in the reason beside the
 *   expected one: up to 79 bytes of each. A space stands for each control character of a reason,
 *   so it is one line. It may be NULL.
 *
 * @return enum csv_status
 *   CSV_OK when every row was accepted, also for a header with no rows. CSV_WRONG_HEADER when the
 *   first record isn't the header of the table. CSV_WRONG_FORM when the text breaks a rule, a row
 *   has another number of fields, or the file is empty. CSV_OPEN_LINE when the last line break is
 *   missing where the table needs it. CSV_CALLBACK_FAILED when visit_row refuses a row.
 *   CSV_TOO_LARGE for a record above the limit, CSV_READ_FAILED when the system refuses,
 *   CSV_NO_MEMORY, and CSV_BAD_ARGUMENT for a stream or a table that is NULL, for a table that is
 *   refused, and for a stream that was set to wide characters.
 */
enum csv_status csv_read_table(FILE *stream, const struct csv_table *table, struct csv_error *error);

/**
 * Refuse a row with a sentence, in a csv_visit_row_function:
 * return csv_refuse_row(error, "the price is no number").
 *
 * @param struct csv_error *error
 *   The error that the function got. With NULL, nothing is written.
 * @param const char *reason
 *   The sentence, without the line. One that is too long for the room is cut behind a whole
 *   character of UTF-8. With NULL, the reason stays as it is.
 *
 * @return enum csv_status
 *   CSV_CALLBACK_FAILED in every case, for the function to give back.
 */
enum csv_status csv_refuse_row(struct csv_error *error, const char *reason);

#endif // CSV_TABLE_H
