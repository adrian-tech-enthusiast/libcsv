#include <string.h>
#include "format.h"

/**
 * Look for a missing cell.
 *
 * @param const char *const *fields
 *   The cells, field_count of them.
 * @param size_t field_count
 *   The number of cells.
 *
 * @return int
 *   1 when the list or one of its cells is NULL; otherwise 0. A list of no cells
 *   may be NULL.
 */
static int is_field_missing(const char *const *fields, size_t field_count) {
  if (field_count == 0) {
    return 0;
  }
  if (fields == NULL) {
    return 1;
  }
  for (size_t i = 0; i < field_count; i++) {
    if (fields[i] == NULL) {
      return 1;
    }
  }
  return 0;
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
  return (first_special_character != NULL);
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
 * Write a cell between quotes, with every quote inside it doubled (RFC 4180,
 * section 2, rule 7).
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
  if (fputc(quote, stream) == EOF) {
    return 1;
  }
  for (size_t i = 0; field[i] != '\0'; i++) {
    if (field[i] == quote) {
      // The first of the two quotes.
      int written_quote = fputc(quote, stream);
      if (written_quote == EOF) {
        return 1;
      }
    }
    if (fputc(field[i], stream) == EOF) {
      return 1;
    }
  }
  if (fputc(quote, stream) == EOF) {
    return 1;
  }
  return 0;
}

/** {@inheritdoc} */
int csv_write_record(FILE *stream, const struct csv_format *format, const char *const *fields, size_t field_count) {
  // Everything is checked before the first byte is written.
  if (stream == NULL) {
    return 1;
  }
  struct csv_format checked_format;
  int format_status = csv_format_check(format, &checked_format);
  if (format_status != 0) {
    return 1;
  }
  if (is_field_missing(fields, field_count) != 0) {
    return 1;
  }

  // Without quotes, one empty cell alone would be an empty line: no cells.
  int is_one_empty_field = (field_count == 1) && (fields[0][0] == '\0');
  for (size_t i = 0; i < field_count; i++) {
    if (i > 0) {
      int written_delimiter = fputc(checked_format.delimiter, stream);
      if (written_delimiter == EOF) {
        return 1;
      }
    }
    int is_quoted = (is_one_empty_field != 0) || (needs_quotes(fields[i], &checked_format) != 0);
    int write_status = 0;
    if (is_quoted != 0) {
      write_status = write_quoted_field(stream, fields[i], checked_format.quote);
    } else {
      write_status = write_plain_field(stream, fields[i]);
    }
    if (write_status != 0) {
      return 1;
    }
  }
  if (fputc('\n', stream) == EOF) {
    return 1;
  }
  return 0;
}
