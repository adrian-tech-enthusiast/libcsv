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

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strutils.h>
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
 * @return int
 *   1 when the field needs quotes; otherwise 0.
 */
static int needs_quotes(const char *field, const struct csv_format *format) {
  // At the start of a file, a reader skips the mark.
  if (st_byte_order_mark_length(field, SIZE_MAX) > 0) {
    return 1;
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
 * @return int
 *   1 when it is; otherwise 0.
 */
static int is_one_empty_field(const char *const *fields, size_t field_count) {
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
 * @return int
 *   0 on success; 1 when the write fails.
 */
static int write_byte(FILE *stream, char byte) {
  if (fputc(byte, stream) == EOF) {
    return 1;
  }
  return 0;
}

/**
 * Write a field as it is.
 *
 * @param FILE *stream
 *   Where the field goes.
 * @param const char *field
 *   The field.
 *
 * @return int
 *   0 on success; 1 when the write fails.
 */
static int write_plain_field(FILE *stream, const char *field) {
  if (fputs(field, stream) == EOF) {
    return 1;
  }
  return 0;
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
 * @return int
 *   0 on success; 1 when a write fails.
 */
static int write_quoted_byte(FILE *stream, char byte, char quote) {
  if (byte == quote) {
    int first_quote_status = write_byte(stream, quote);
    if (first_quote_status != 0) {
      return 1;
    }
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
 * @return int
 *   0 on success; 1 when a write fails.
 */
static int write_quoted_field(FILE *stream, const char *field, char quote) {
  if (write_byte(stream, quote) != 0) {
    return 1;
  }
  for (size_t i = 0; field[i] != '\0'; i++) {
    if (write_quoted_byte(stream, field[i], quote) != 0) {
      return 1;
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
 * @return int
 *   0 on success; 1 when a write fails.
 */
static int write_field(FILE *stream, const struct csv_format *format, const char *field) {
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
 * @return int
 *   0 on success; 1 when a write fails.
 */
static int write_fields(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count) {
  if (is_one_empty_field(fields, field_count)) {
    // Without quotes it would be an empty line: no fields.
    return write_quoted_field(stream, fields[0], format->quote);
  }
  for (size_t i = 0; i < field_count; i++) {
    if (i > 0 && write_byte(stream, format->delimiter) != 0) {
      return 1;
    }
    if (write_field(stream, format, fields[i]) != 0) {
      return 1;
    }
  }
  return 0;
}

/** {@inheritdoc} */
int csv_write_record(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count) {
  // Everything is checked before the first byte is written.
  if (stream == NULL || !st_are_given(fields, field_count)) {
    return 1;
  }
  struct csv_format checked_format;
  if (csv_internal_format_check(format, &checked_format) != 0) {
    return 1;
  }

  // After a write that failed, the stream can end with a part of a record.
  if (ferror(stream) != 0) {
    return 1;
  }
  if (write_fields(stream, &checked_format, fields, field_count) != 0) {
    return 1;
  }
  return write_byte(stream, '\n');
}
