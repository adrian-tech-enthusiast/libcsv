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
 * @file write_field.c
 * @brief Write one field of a record, with quotes where it needs them.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <utf8.h>
#include "write_field.h"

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

/** {@inheritdoc} */
enum csv_status csv_internal_write_field(FILE *stream, const struct csv_format *format, const char *field, size_t index, size_t field_count) {
  if (index > 0 && write_byte(stream, format->delimiter) != CSV_OK) {
    return CSV_WRITE_FAILED;
  }
  bool is_empty_line = (field_count == 1 && field[0] == '\0');
  if (is_empty_line || needs_quotes(field, format)) {
    return write_quoted_field(stream, field, format->quote);
  }
  return write_plain_field(stream, field);
}

/** {@inheritdoc} */
enum csv_status csv_internal_end_line(FILE *stream) {
  return write_byte(stream, '\n');
}
