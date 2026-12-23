#include <limits.h>
#include <string.h>
#include "format.h"

_Static_assert(CHAR_BIT == 8, "libcsv needs bytes of 8 bits: the byte-order mark is three of them, and a byte above 127 is a part of a character");

/**
 * The last ASCII character. In UTF-8 a byte above it is only a part of a
 * character.
 */
#define LAST_ASCII_CHARACTER 127

/**
 * The format of a caller that gives none: the one of RFC 4180, section 2, rules 4
 * and 5.
 */
static const struct csv_format default_format = {.delimiter = ',', .quote = '"'};

/**
 * Tell whether a character can be a delimiter or a quote.
 *
 * @param char character
 *   The character.
 *
 * @return int
 *   1 when it can; otherwise 0.
 */
static int is_format_character(char character) {
  if ((character == '\0') || (character == '\r') || (character == '\n')) {
    return 0;
  }
  // A char may be signed, and a byte above 127 is then a negative number.
  unsigned char byte = (unsigned char)character;
  return (byte <= LAST_ASCII_CHARACTER);
}

/** {@inheritdoc} */
int csv_format_check(const struct csv_format *format, struct csv_format *checked_format) {
  if (format == NULL) {
    *checked_format = default_format;
    return 0;
  }
  if ((is_format_character(format->delimiter) == 0) || (is_format_character(format->quote) == 0)) {
    return 1;
  }
  // A quote that is the delimiter too could mean either.
  if (format->delimiter == format->quote) {
    return 1;
  }
  *checked_format = *format;
  return 0;
}

/** {@inheritdoc} */
size_t csv_format_mark_length(const char *text, size_t length) {
  if (length < CSV_BYTE_ORDER_MARK_LENGTH) {
    return 0;
  }
  if (memcmp(text, CSV_BYTE_ORDER_MARK, CSV_BYTE_ORDER_MARK_LENGTH) != 0) {
    return 0;
  }
  return CSV_BYTE_ORDER_MARK_LENGTH;
}
