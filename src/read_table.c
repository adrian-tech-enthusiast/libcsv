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
 * @file read_table.c
 * @brief Read a table whose header is known, and give its rows to a visitor.
 */

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <str.h>
#include <str_rule_exceptions.h>
#include <utf8.h>
#include "../include/csv_table.h"
#include "error.h"
#include "format.h"
#include "reader.h"

/**
 * The room for a name in the reason for a wrong header, with its closing zero byte. Two of
 * them and the sentence fit into CSV_REASON_SIZE.
 */
#define SHOWN_NAME_SIZE 80

/**
 * The reading of one table: what the caller of csv_read_table() gave, the reader, and the answer.
 */
struct table_reading {

  /**
   * The table.
   *
   * @var const struct csv_table *table.
   */
  const struct csv_table *table;

  /**
   * The reader of the file.
   *
   * @var struct csv_reader *reader.
   */
  struct csv_reader *reader;

  /**
   * Why the table is refused. Its status is the answer of csv_read_table().
   *
   * @var struct csv_error error.
   */
  struct csv_error error;
};

/**
 * Look for a member of a table that csv_read_table() can't work with.
 *
 * @param const struct csv_table *table
 *   The table.
 *
 * @return const char*
 *   What is wrong with the first one; NULL when all are fine.
 */
static const char* find_wrong_member(const struct csv_table *table) {
  if (table->columns == NULL) {
    return "the list of columns is NULL";
  }
  if (table->column_count == 0) {
    return "the table has no columns";
  }
  if (table->visit_row == NULL) {
    return "visit_row is NULL";
  }
  if (!str_are_given(table->columns, table->column_count)) {
    return "a column name is NULL";
  }
  return (csv_check_format(table->format) == CSV_OK) ? NULL : CSV_FORMAT_REASON;
}

/**
 * Look for an argument that csv_read_table() can't work with.
 *
 * @param const FILE *stream
 *   The file.
 * @param const struct csv_table *table
 *   The table.
 *
 * @return const char*
 *   What is wrong with the first one; NULL when both are fine.
 */
static const char* find_wrong_argument(const FILE *stream, const struct csv_table *table) {
  if (stream == NULL) {
    return "the stream is NULL";
  }
  if (table == NULL) {
    return "the table is NULL";
  }
  return find_wrong_member(table);
}

/**
 * Refuse the table.
 *
 * @param struct table_reading *reading
 *   The reading. Its error gets the three parts of the refusal.
 * @param enum csv_status status
 *   The kind of the refusal.
 * @param size_t line
 *   The line that it is about, or 0.
 * @param const char *reason
 *   The reason, without the line.
 *
 * @return enum csv_status
 *   The status, as it was given.
 */
static enum csv_status refuse_table(struct table_reading *reading, enum csv_status status, size_t line, const char *reason) {
  csv_internal_set_error(&reading->error, status, line, reason);
  return status;
}

/**
 * Check that a record's line has its line break, when the table asks for it.
 *
 * @param struct table_reading *reading
 *   The reading. Its error says so when the line break is missing.
 * @param const struct csv_record *record
 *   The record that the reader gave last.
 *
 * @return enum csv_status
 *   CSV_OK when nothing is missing; otherwise CSV_OPEN_LINE.
 */
static enum csv_status check_line_break(struct table_reading *reading, const struct csv_record *record) {
  if (!reading->table->needs_last_line_break || !csv_reader_has_open_line(reading->reader)) {
    return CSV_OK;
  }
  return refuse_table(reading, CSV_OPEN_LINE, record->line_number, "the file ends without a line break, so it can be cut off");
}

/**
 * Refuse a header with a wrong name, and show it beside the expected one.
 *
 * @param struct table_reading *reading
 *   The reading. Its error gets the refusal.
 * @param const struct csv_record *header
 *   The header.
 * @param size_t index
 *   Which name is wrong, from 0.
 *
 * @return enum csv_status
 *   CSV_WRONG_HEADER.
 */
static enum csv_status refuse_name(struct table_reading *reading, const struct csv_record *header, size_t index) {
  char found_name[SHOWN_NAME_SIZE];
  char expected_name[SHOWN_NAME_SIZE];

  // The start of a longer name is enough: the error has the line and the number too.
  str_copy_text_into(header->fields[index], found_name, sizeof(found_name));
  str_copy_text_into(reading->table->columns[index], expected_name, sizeof(expected_name));

  char reason[CSV_REASON_SIZE];

  // It fits, with a number of 20 digits and two names of 79 bytes: this is the longest reason.
  str_format_text(reason, sizeof(reason), "the header field %zu is \"%s\", and \"%s\" is expected", index + 1, found_name, expected_name);

  // A quoted name can have a line break, and the reason is one line.
  utf8_replace_controls(reason);
  return refuse_table(reading, CSV_WRONG_HEADER, header->line_number, reason);
}

/**
 * Check that the header holds the expected names in their order.
 *
 * @param struct table_reading *reading
 *   The reading. Its error gets the refusal when the header is wrong.
 * @param const struct csv_record *header
 *   The header.
 *
 * @return enum csv_status
 *   CSV_OK when the header is as expected; otherwise CSV_WRONG_HEADER.
 */
static enum csv_status check_header(struct table_reading *reading, const struct csv_record *header) {
  const struct csv_table *table = reading->table;
  if (header->field_count != table->column_count) {
    const char *ending = (header->field_count == 1) ? "" : "s";
    char reason[CSV_REASON_SIZE];
    str_format_text(reason, sizeof(reason), "the header has %zu field%s, and should have %zu", header->field_count, ending, table->column_count); // It fits, with two numbers of 20 digits.
    return refuse_table(reading, CSV_WRONG_HEADER, header->line_number, reason);
  }
  for (size_t i = 0; i < table->column_count; i++) {
    if (strcmp(header->fields[i], table->columns[i]) != 0) {
      return refuse_name(reading, header, i);
    }
  }
  return CSV_OK;
}

/**
 * Check that a row has as many fields as the header.
 *
 * @param struct table_reading *reading
 *   The reading. Its error gets the refusal when the row is wrong.
 * @param const struct csv_record *row
 *   The row.
 *
 * @return enum csv_status
 *   CSV_OK when the row has that many fields; otherwise CSV_WRONG_FORM.
 */
static enum csv_status check_row(struct table_reading *reading, const struct csv_record *row) {
  size_t column_count = reading->table->column_count;
  if (row->field_count == column_count) {
    return CSV_OK;
  }
  const char *ending = (row->field_count == 1) ? "" : "s";
  char reason[CSV_REASON_SIZE];
  str_format_text(reason, sizeof(reason), "it has %zu field%s, and the header has %zu", row->field_count, ending, column_count); // It fits, with two numbers of 20 digits.
  return refuse_table(reading, CSV_WRONG_FORM, row->line_number, reason);
}

/**
 * Finish the error of a row that the visitor refused. The visitor wrote the reason, or nothing.
 *
 * @param struct csv_error *error
 *   The error that the visitor got.
 * @param size_t line
 *   The line of the row.
 *
 * @return enum csv_status
 *   CSV_CALLBACK_FAILED.
 */
static enum csv_status finish_visitor_error(struct csv_error *error, size_t line) {
  // The visitor may have filled the room without a zero byte, and cut its last character.
  size_t length = str_end_text(error->reason, CSV_REASON_SIZE);
  if (length == 0) {
    csv_internal_set_error(error, CSV_CALLBACK_FAILED, line, "the visitor refused the row");
    return CSV_CALLBACK_FAILED;
  }

  // A reason mostly shows a field, which can have a line break, and the reason is one line.
  utf8_replace_controls(error->reason);
  error->status = CSV_CALLBACK_FAILED;
  error->line = line;
  error->system_error = 0;
  return CSV_CALLBACK_FAILED;
}

/**
 * Give a row to the visitor.
 *
 * @param struct table_reading *reading
 *   The reading. Its error gets the refusal of the visitor.
 * @param const struct csv_record *row
 *   The row, already checked.
 *
 * @return enum csv_status
 *   CSV_OK when the visitor accepts the row; otherwise CSV_CALLBACK_FAILED.
 */
static enum csv_status visit_row(struct table_reading *reading, const struct csv_record *row) {
  // csv_read_record() has cleared the error when it gave the row.
  const struct csv_table *table = reading->table;
  if (table->visit_row(row, &reading->error, table->context) != CSV_OK) {
    return finish_visitor_error(&reading->error, row->line_number);
  }
  return CSV_OK;
}

/**
 * Read the header, the first record of the file.
 *
 * @param struct table_reading *reading
 *   The reading. Its error gets the refusal when there is no header, or a wrong one.
 *
 * @return enum csv_status
 *   CSV_OK when the header is as expected; otherwise the kind of the refusal.
 */
static enum csv_status read_header(struct table_reading *reading) {
  const struct csv_record *header = NULL;
  enum csv_record_status found = csv_read_record(reading->reader, &header, &reading->error);
  if (found == CSV_END) {
    // An empty file isn't a table of another kind, so its form is what is wrong.
    return refuse_table(reading, CSV_WRONG_FORM, 1, "the file has no header");
  }
  if (found == CSV_RECORD_FAILED) {
    return reading->error.status;
  }
  enum csv_status status = check_line_break(reading, header);
  return (status == CSV_OK) ? check_header(reading, header) : status;
}

/**
 * Check a row after the header, and give it to the visitor.
 *
 * @param struct table_reading *reading
 *   The reading. Its error gets the refusal.
 * @param const struct csv_record *row
 *   The row.
 *
 * @return enum csv_status
 *   CSV_OK when the row is right and the visitor accepts it; otherwise the kind of the refusal.
 */
static enum csv_status take_row(struct table_reading *reading, const struct csv_record *row) {
  enum csv_status status = check_line_break(reading, row);
  if (status == CSV_OK) {
    status = check_row(reading, row);
  }
  return (status == CSV_OK) ? visit_row(reading, row) : status;
}

/**
 * Read each row after the header, and give it to the visitor.
 *
 * @param struct table_reading *reading
 *   The reading. Its error says afterwards how it went.
 */
static void read_rows(struct table_reading *reading) {
  const struct csv_record *row = NULL;
  enum csv_record_status found = csv_read_record(reading->reader, &row, &reading->error);
  while (found == CSV_RECORD) {
    if (take_row(reading, row) != CSV_OK) {
      return;
    }

    // It clears the error too, in which a visitor may have written something for a good row.
    found = csv_read_record(reading->reader, &row, &reading->error);
  }
}

/** {@inheritdoc} */
enum csv_status csv_read_table(FILE *stream, const struct csv_table *table, struct csv_error *error) {
  struct table_reading reading = {.table = table};
  const char *wrong_argument = find_wrong_argument(stream, table);
  if (wrong_argument != NULL) {
    csv_internal_set_error(error, CSV_BAD_ARGUMENT, 0, wrong_argument);
    return CSV_BAD_ARGUMENT;
  }

  // A table that names no limit has one all the same: a quote that is missing makes the rest of the
  // file one record.
  size_t max_record_size = (table->max_record_size == 0) ? CSV_DEFAULT_RECORD_SIZE : table->max_record_size;
  reading.reader = csv_internal_reader_create(stream, table->format, max_record_size, CSV_READER_BLOCK_SIZE, &reading.error);
  if (reading.reader != NULL && read_header(&reading) == CSV_OK) {
    read_rows(&reading);
  }
  csv_reader_destroy(&reading.reader);
  csv_internal_copy_error(error, &reading.error);
  return reading.error.status;
}

/** {@inheritdoc} */
enum csv_status csv_refuse_row(struct csv_error *error, const char *reason) {
  if (error != NULL && reason != NULL) {
    str_copy_text_into(reason, error->reason, sizeof(error->reason));
  }
  return CSV_CALLBACK_FAILED;
}
