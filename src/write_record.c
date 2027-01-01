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
 * @file write_record.c
 * @brief Write one record, with quotes around the fields that need them.
 */

#include <errno.h>
#include <stdio.h>
#include <wchar.h>
#include <str.h>
#include "../include/csv_writer.h"
#include "format.h"
#include "write_field.h"

/**
 * Write a record with its line break.
 *
 * @param FILE *stream
 *   Where the record goes.
 * @param const struct csv_format *format
 *   The delimiter and the quote.
 * @param const char *const *fields
 *   The fields, field_count of them.
 * @param size_t field_count
 *   The number of fields.
 *
 * @return enum csv_status
 *   CSV_OK or CSV_WRITE_FAILED.
 */
static enum csv_status write_line(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count) {
  for (size_t i = 0; i < field_count; i++) {
    if (csv_internal_write_field(stream, format, fields[i], i, field_count) != CSV_OK) {
      return CSV_WRITE_FAILED;
    }
  }
  return csv_internal_end_line(stream);
}

/** {@inheritdoc} */
enum csv_status csv_write_record(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count, int *system_error_out) {
  if (system_error_out != NULL) {
    *system_error_out = 0;
  }

  // Everything is checked before the first byte is written.
  if (stream == NULL || !str_are_given(fields, field_count) || csv_check_format(format) != CSV_OK) {
    return CSV_BAD_ARGUMENT;
  }

  // libfile has file_is_wide_stream() for this, but libcsv needs nothing else of libfile.
  if (fwide(stream, 0) > 0) {
    return CSV_BAD_ARGUMENT;
  }

  // After a write that failed, the stream can end with a part of a record.
  if (ferror(stream) != 0) {
    return CSV_WRITE_FAILED;
  }
  struct csv_format used_format = csv_internal_choose_format(format);
  errno = 0;
  enum csv_status status = write_line(stream, &used_format, fields, field_count);
  if (status != CSV_OK && system_error_out != NULL) {
    *system_error_out = errno;
  }
  return status;
}
