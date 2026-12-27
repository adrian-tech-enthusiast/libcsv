/**
 * @file write_record.c
 * @brief Write one record, with quotes around the cells that need them.
 */
#include <string.h>
#include "format.h"

/**
 * Tell whether every cell is there.
 *
 * @param const char *const *fields
 *   The cells, field_count of them.
 * @param size_t field_count
 *   The number of cells.
 *
 * @return int
 *   1 when neither the list nor one of its cells is NULL; otherwise 0. A list of no
 *   cells may be NULL.
 */
static int fields_are_given(const char *const *fields, size_t field_count) {
  if (field_count == 0) {
    return 1;
  }
  if (fields == NULL) {
    return 0;
  }
  for (size_t i = 0; i < field_count; i++) {
    if (fields[i] == NULL) {
      return 0;
    }
  }
  return 1;
}

/**
 * Tell whether a cell would read back as something else without quotes: RFC 4180,
 * section 2, rule 6, and a CR, an LF or a byte-order mark by itself.
 *
 * @param const char *field
 *   The cell.
 * @param const struct csv_format *format
 *   The delimiter and the quote.
 *
 * @return int
 *   1 when the cell needs quotes; otherwise 0.
 */
static int needs_quotes(const char *field, const struct csv_format *format) {
  // At the start of a file, a reader skips the mark.
  if (strncmp(field, CSV_BYTE_ORDER_MARK, CSV_BYTE_ORDER_MARK_LENGTH) == 0) {
    return 1;
  }
  const char special_characters[] = {format->delimiter, format->quote, '\r', '\n', '\0'};
  const char *first_special_character = strpbrk(field, special_characters);
  return first_special_character != NULL;
}

/**
 * Tell whether a record is one empty cell alone.
 *
 * @param const char *const *fields
 *   The cells, field_count of them.
 * @param size_t field_count
 *   The number of cells.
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
 * Write a cell as it is.
 *
 * @param FILE *stream
 *   Where the cell goes.
 * @param const char *field
 *   The cell.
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
 * Write one byte of a quoted cell. A quote is doubled (RFC 4180, section 2, rule 7).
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
 * Write a cell between quotes.
 *
 * @param FILE *stream
 *   Where the cell goes.
 * @param const char *field
 *   The cell.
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
 * Write a cell, with quotes when it needs them.
 *
 * @param FILE *stream
 *   Where the cell goes.
 * @param const struct csv_format *format
 *   The delimiter and the quote.
 * @param const char *field
 *   The cell.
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
 * Write the cells of a record, with a delimiter between two of them.
 *
 * @param FILE *stream
 *   Where the cells go.
 * @param const struct csv_format *format
 *   The delimiter and the quote.
 * @param const char *const *fields
 *   The cells, field_count of them.
 * @param size_t field_count
 *   The number of cells.
 *
 * @return int
 *   0 on success; 1 when a write fails.
 */
static int write_fields(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count) {
  if (is_one_empty_field(fields, field_count)) {
    // Without quotes it would be an empty line: no cells.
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
  if (stream == NULL || !fields_are_given(fields, field_count)) {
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
