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
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strutils.h>
#include "reader.h"
#include "refusal.h"

/**
 * The room for a name in the reason for a wrong header, with its closing zero byte. Two of
 * them and the sentence fit into CSV_REASON_SIZE.
 */
#define SHOWN_NAME_SIZE 80

/**
 * The reading of one table: what the caller of csv_read_table() gave, and the reader.
 */
struct table_reading {

  /**
   * The table.
   *
   * @var const struct csv_table *table.
   */
  const struct csv_table *table;

  /**
   * Room of CSV_REASON_SIZE bytes for the reason of a refusal.
   *
   * @var char *reason.
   */
  char *reason;

  /**
   * The reader of the file.
   *
   * @var struct csv_reader *reader.
   */
  struct csv_reader *reader;
};

/**
 * Look for a member of a table that csv_read_table() can't work with. The format isn't looked
 * at here: the reader refuses a wrong one.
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
  if (!st_are_given(table->columns, table->column_count)) {
    return "a column name is NULL";
  }
  return NULL;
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
 * Refuse the table with a finished reason.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason.
 * @param const char *reason
 *   The reason.
 *
 * @return int
 *   1 always.
 */
static int refuse_table(const struct table_reading *reading, const char *reason) {
  csv_internal_refusal_copy(reason, reading->reason);
  return 1;
}

/**
 * Refuse the table with the reason that its reader gives.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason.
 *
 * @return int
 *   1 always.
 */
static int refuse_as_reader(const struct table_reading *reading) {
  const char *reason = csv_reader_error(reading->reader);
  return refuse_table(reading, reason);
}

/**
 * Check that a record's line has its line break, when the table asks for it.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason when the line break is missing.
 * @param const struct csv_record *record
 *   The record that the reader gave last.
 *
 * @return int
 *   0 when nothing is missing; otherwise 1.
 */
static int check_line_break(const struct table_reading *reading, const struct csv_record *record) {
  if (reading->table->needs_last_line_break == 0 || !csv_reader_has_open_line(reading->reader)) {
    return 0;
  }
  csv_internal_refusal_write_line(record->line_number, "the file ends without a line break, so it can be cut off", reading->reason);
  return 1;
}

/**
 * Refuse a header with a wrong name, and show it beside the expected one.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason.
 * @param const struct csv_record *header
 *   The header.
 * @param size_t index
 *   Which name is wrong, from 0.
 *
 * @return int
 *   1 always.
 */
static int refuse_name(const struct table_reading *reading, const struct csv_record *header, size_t index) {
  char found_name[SHOWN_NAME_SIZE];
  char expected_name[SHOWN_NAME_SIZE];

  // The start of a longer name is enough: the reason has the line and the number too.
  (void)st_copy_start(header->fields[index], SIZE_MAX, found_name, sizeof(found_name));
  (void)st_copy_start(reading->table->columns[index], SIZE_MAX, expected_name, sizeof(expected_name));

  // It fits, with two numbers of 20 digits and two names of 79 bytes: this is the longest reason.
  (void)snprintf(reading->reason, CSV_REASON_SIZE, "line %zu: the header field %zu is \"%s\", and \"%s\" is expected", header->line_number, index + 1, found_name, expected_name);

  // A quoted name can have a line break, and the reason is one line.
  st_replace_controls(reading->reason);
  return 1;
}

/**
 * Check that the header holds the expected names in their order.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason when the header is wrong.
 * @param const struct csv_record *header
 *   The header.
 *
 * @return int
 *   0 when the header is as expected; otherwise 1.
 */
static int check_header(const struct table_reading *reading, const struct csv_record *header) {
  if (header->field_count != reading->table->column_count) {
    // It fits, with three numbers of 20 digits.
    (void)snprintf(reading->reason, CSV_REASON_SIZE, "line %zu: the header has %zu fields, and %zu are expected", header->line_number, header->field_count, reading->table->column_count);
    return 1;
  }
  for (size_t i = 0; i < reading->table->column_count; i++) {
    if (strcmp(header->fields[i], reading->table->columns[i]) != 0) {
      return refuse_name(reading, header, i);
    }
  }
  return 0;
}

/**
 * Check that a row has as many fields as the header.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason when the row is wrong.
 * @param const struct csv_record *row
 *   The row.
 *
 * @return int
 *   0 when the row has that many fields; otherwise 1.
 */
static int check_row(const struct table_reading *reading, const struct csv_record *row) {
  if (row->field_count != reading->table->column_count) {
    // It fits, with three numbers of 20 digits.
    (void)snprintf(reading->reason, CSV_REASON_SIZE, "line %zu: it has %zu fields, and the header has %zu", row->line_number, row->field_count, reading->table->column_count);
    return 1;
  }
  return 0;
}

/**
 * Give a row to the visitor.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason when the visitor refuses the row.
 * @param const struct csv_record *row
 *   The row, already checked.
 *
 * @return int
 *   0 when the visitor accepts the row; otherwise 1.
 */
static int visit_row(const struct table_reading *reading, const struct csv_record *row) {
  char visitor_reason[CSV_REASON_SIZE] = "";
  int visitor_status = reading->table->visit_row(row, reading->table->context, visitor_reason);
  if (visitor_status == 0) {
    return 0;
  }

  // The visitor may have filled the whole room, without a zero byte at its end.
  visitor_reason[CSV_REASON_SIZE - 1] = '\0';
  const char *text = (visitor_reason[0] == '\0') ? "the visitor refused the row" : visitor_reason;
  csv_internal_refusal_write_line(row->line_number, text, reading->reason);
  return 1;
}

/**
 * Read the header, the first record of the file.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason when there is no header, or a wrong one.
 *
 * @return int
 *   0 when the header is as expected; otherwise 1.
 */
static int read_header(const struct table_reading *reading) {
  const struct csv_record *header = NULL;
  enum csv_status status = csv_read_record(reading->reader, &header);
  if (status == CSV_END) {
    return refuse_table(reading, "line 1: the file has no header");
  }
  if (status == CSV_FAILURE) {
    return refuse_as_reader(reading);
  }
  if (check_line_break(reading, header) != 0) {
    return 1;
  }
  return check_header(reading, header);
}

/**
 * Read each row after the header, and give it to the visitor.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason of a refusal, or the empty text.
 *
 * @return int
 *   0 when the file ends after rows of the right shape; 1 when a row is wrong, or the
 *   reader or the visitor refuses.
 */
static int read_rows(const struct table_reading *reading) {
  const struct csv_record *row = NULL;
  enum csv_status status = csv_read_record(reading->reader, &row);
  while (status == CSV_RECORD) {
    if (check_line_break(reading, row) != 0 || check_row(reading, row) != 0 || visit_row(reading, row) != 0) {
      return 1;
    }
    status = csv_read_record(reading->reader, &row);
  }
  if (status == CSV_FAILURE) {
    return refuse_as_reader(reading);
  }
  reading->reason[0] = '\0';
  return 0;
}

/**
 * Read the header and the rows.
 *
 * @param const struct table_reading *reading
 *   The reading. Its room gets the reason of a refusal, or the empty text.
 *
 * @return int
 *   0 on success; 1 when the table is refused.
 */
static int read_records(const struct table_reading *reading) {
  if (read_header(reading) != 0) {
    return 1;
  }
  return read_rows(reading);
}

/** {@inheritdoc} */
int csv_read_table(FILE *stream, const struct csv_table *table, char reason[CSV_REASON_SIZE]) {
  if (reason == NULL) {
    return 1;
  }
  struct table_reading reading = {.table = table, .reason = reason, .reader = NULL};
  const char *early_reason = find_wrong_argument(stream, table);
  if (early_reason != NULL) {
    return refuse_table(&reading, early_reason);
  }
  reading.reader = csv_internal_reader_create(stream, table->format, table->max_record_size, CSV_READER_BLOCK_SIZE, &early_reason);
  if (reading.reader == NULL) {
    return refuse_table(&reading, early_reason);
  }
  int status = read_records(&reading);
  csv_reader_destroy(reading.reader);
  return status;
}
