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
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <str.h>
#include <utf8.h>
#include "../include/csv_writer.h"
#include "format.h"

/**
 * Tell whether a field would read back as something else without quotes: RFC 4180,
 * section 2, rule 6, and a CR, an LF or a byte-order mark by itself.
 *
 * @param const char *field
 *   The field.
 * @param const struct csv_format *format
 *   The delimiter and the quote.
 *
 * @return bool
 *   True when the field needs quotes.
 */
static bool needs_quotes(const char *field, const struct csv_format *format) {
  // At the start of a file, a reader skips the mark.
  if (utf8_measure_byte_order_mark(field, SIZE_MAX) > 0) {
    return true;
  }
  const char special_characters[] = {format->delimiter, format->quote, '\r', '\n', '\0'};
  const char *first_special_character = strpbrk(field, special_characters);
  return first_special_character != NULL;
}

/**
 * Tell whether a record is one empty field alone.
 *
 * @param const char *const *fields
 *   The fields, field_count of them.
 * @param size_t field_count
 *   The number of fields.
 *
 * @return bool
 *   True when it is.
 */
static bool is_one_empty_field(const char *const *fields, size_t field_count) {
  return field_count == 1 && fields[0][0] == '\0';
}

/**
 * Write one byte.
 *
 * @param FILE *stream
 *   Where the byte goes.
 * @param char byte
 *   The byte.
 *
 * @return enum csv_status
 *   CSV_OK or CSV_WRITE_FAILED.
 */
static enum csv_status write_byte(FILE *stream, char byte) {
  if (fputc(byte, stream) == EOF) {
    return CSV_WRITE_FAILED;
  }
  return CSV_OK;
}

/**
 * Write a field as it is.
 *
 * @param FILE *stream
 *   Where the field goes.
 * @param const char *field
 *   The field.
 *
 * @return enum csv_status
 *   CSV_OK or CSV_WRITE_FAILED.
 */
static enum csv_status write_plain_field(FILE *stream, const char *field) {
  if (fputs(field, stream) == EOF) {
    return CSV_WRITE_FAILED;
  }
  return CSV_OK;
}

/**
 * Write one byte of a quoted field. A quote is doubled (RFC 4180, section 2, rule 7).
 *
 * @param FILE *stream
 *   Where the byte goes.
 * @param char byte
 *   The byte.
 * @param char quote
 *   The quote.
 *
 * @return enum csv_status
 *   CSV_OK or CSV_WRITE_FAILED.
 */
static enum csv_status write_quoted_byte(FILE *stream, char byte, char quote) {
  if (byte == quote && write_byte(stream, quote) != CSV_OK) {
    return CSV_WRITE_FAILED;
  }
  return write_byte(stream, byte);
}

/**
 * Write a field between quotes.
 *
 * @param FILE *stream
 *   Where the field goes.
 * @param const char *field
 *   The field.
 * @param char quote
 *   The quote.
 *
 * @return enum csv_status
 *   CSV_OK or CSV_WRITE_FAILED.
 */
static enum csv_status write_quoted_field(FILE *stream, const char *field, char quote) {
  if (write_byte(stream, quote) != CSV_OK) {
    return CSV_WRITE_FAILED;
  }
  for (size_t i = 0; field[i] != '\0'; i++) {
    if (write_quoted_byte(stream, field[i], quote) != CSV_OK) {
      return CSV_WRITE_FAILED;
    }
  }
  return write_byte(stream, quote);
}

/**
 * Write a field, with quotes when it needs them.
 *
 * @param FILE *stream
 *   Where the field goes.
 * @param const struct csv_format *format
 *   The delimiter and the quote.
 * @param const char *field
 *   The field.
 *
 * @return enum csv_status
 *   CSV_OK or CSV_WRITE_FAILED.
 */
static enum csv_status write_field(FILE *stream, const struct csv_format *format, const char *field) {
  if (needs_quotes(field, format)) {
    return write_quoted_field(stream, field, format->quote);
  }
  return write_plain_field(stream, field);
}

/**
 * Write the fields of a record, with a delimiter between two of them.
 *
 * @param FILE *stream
 *   Where the fields go.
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
static enum csv_status write_fields(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count) {
  if (is_one_empty_field(fields, field_count)) {
    // Without quotes it would be an empty line: no fields.
    return write_quoted_field(stream, fields[0], format->quote);
  }
  for (size_t i = 0; i < field_count; i++) {
    if (i > 0 && write_byte(stream, format->delimiter) != CSV_OK) {
      return CSV_WRITE_FAILED;
    }
    if (write_field(stream, format, fields[i]) != CSV_OK) {
      return CSV_WRITE_FAILED;
    }
  }
  return CSV_OK;
}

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
  if (write_fields(stream, format, fields, field_count) != CSV_OK) {
    return CSV_WRITE_FAILED;
  }
  return write_byte(stream, '\n');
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
