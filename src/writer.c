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
 * @file writer.c
 * @brief Write a table whose columns are known, cell by cell.
 */

#include <errno.h>
#include <stdio.h>
#include <str_number.h>
#include "../include/csv_writer.h"
#include "format.h"
#include "write_field.h"

/**
 * The room for the digits of the largest size_t, 20 of them, and the closing zero byte.
 */
#define SIZE_TEXT_SIZE 21

/**
 * Look at a writer before its next step, and stop it when its stream has an error.
 *
 * The program may flush the stream between two rows, and a part of the table is lost when that
 * fails. So no row goes on behind it.
 *
 * @param struct csv_writer *writer
 *   The writer, or NULL.
 *
 * @return enum csv_status
 *   CSV_OK when it can go on. CSV_BAD_ARGUMENT when it was never started, or is finished;
 *   otherwise why it has stopped.
 */
static enum csv_status check_writer(struct csv_writer *writer) {
  if (writer == NULL || writer->stream == NULL) {
    return CSV_BAD_ARGUMENT;
  }
  if (writer->status == CSV_OK && ferror(writer->stream) != 0) {
    writer->status = CSV_WRITE_FAILED;
  }
  return writer->status;
}

/**
 * Keep how a write went.
 *
 * @param struct csv_writer *writer
 *   The writer.
 * @param enum csv_status status
 *   What the write gave, with the system's number in errno when it failed.
 */
static void keep_status(struct csv_writer *writer, enum csv_status status) {
  writer->status = status;
  writer->system_error = (status == CSV_OK) ? 0 : errno;
}

/** {@inheritdoc} */
struct csv_writer csv_writer_start(FILE *stream, const struct csv_format *format, const char *const *columns, size_t column_count) {
  struct csv_writer writer = {.stream = stream, .column_count = column_count, .status = CSV_BAD_ARGUMENT};
  writer.format = csv_internal_choose_format(format);

  // A header without a name would be an empty line, and no row could ever have a cell.
  if (column_count > 0) {
    writer.status = csv_write_record(stream, format, columns, column_count, &writer.system_error);
  }
  return writer;
}

/** {@inheritdoc} */
void csv_writer_add_text(struct csv_writer *writer, const char *text) {
  if (check_writer(writer) != CSV_OK) {
    return;
  }

  // A cell too many is the first one of the next row when the end of this one was forgotten.
  if (text == NULL || writer->cell_count == writer->column_count) {
    writer->status = CSV_BAD_ARGUMENT;
    return;
  }
  errno = 0;
  enum csv_status status = csv_internal_write_field(writer->stream, &writer->format, text, writer->cell_count, writer->column_count);
  keep_status(writer, status);
  writer->cell_count++;
}

/** {@inheritdoc} */
void csv_writer_add_size(struct csv_writer *writer, size_t number) {
  char text[SIZE_TEXT_SIZE];
  (void)snprintf(text, sizeof(text), "%zu", number); // It fits: the room is that of the largest number.
  csv_writer_add_text(writer, text);
}

/** {@inheritdoc} */
void csv_writer_add_double(struct csv_writer *writer, double value) {
  char text[STR_DOUBLE_TEXT_SIZE];
  str_write_double(value, text);
  csv_writer_add_text(writer, text);
}

/** {@inheritdoc} */
void csv_writer_end_row(struct csv_writer *writer) {
  if (check_writer(writer) != CSV_OK) {
    return;
  }
  if (writer->cell_count != writer->column_count) {
    writer->status = CSV_BAD_ARGUMENT;
    return;
  }
  errno = 0;
  enum csv_status status = csv_internal_end_line(writer->stream);
  keep_status(writer, status);
  writer->cell_count = 0;
}

/** {@inheritdoc} */
enum csv_status csv_writer_finish(struct csv_writer *writer, int *system_error_out) {
  if (system_error_out != NULL) {
    *system_error_out = 0;
  }
  enum csv_status status = check_writer(writer);
  if (writer == NULL) {
    return status;
  }
  if (system_error_out != NULL) {
    *system_error_out = writer->system_error;
  }
  if (status == CSV_OK && writer->cell_count > 0) {
    status = CSV_BAD_ARGUMENT;
  }

  // From here on it is like a writer that was never started.
  *writer = (struct csv_writer){.stream = NULL};
  return status;
}
