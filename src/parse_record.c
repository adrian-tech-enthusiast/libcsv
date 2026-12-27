/**
 * @file parse_record.c
 * @brief Read the one record of a text that is in memory.
 */
#include <stdint.h>
#include <allocator.h>
#include "format.h"
#include "parser.h"

/**
 * Give a text to a parser, which has to find one record in it.
 *
 * @param struct csv_parser *parser
 *   The parser, at the start of the text. It holds the record afterwards.
 * @param const char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 *
 * @return int
 *   0 on success; 1 when the text is refused, or holds more than one record.
 */
static int take_whole_text(struct csv_parser *parser, const char *text, size_t length) {
  size_t mark_length = csv_format_mark_length(text, length);
  size_t record_length = length - mark_length;
  size_t used_length = 0;
  enum csv_parser_result result = csv_parser_take(parser, text + mark_length, record_length, &used_length);
  if (result == CSV_PARSER_MORE) {
    result = csv_parser_finish(parser);
  }
  // CSV_PARSER_END is an empty text: a record with no cells.
  if (result == CSV_PARSER_REFUSED || used_length < record_length) {
    return 1;
  }
  return 0;
}

/**
 * Read the record of a text.
 *
 * @param struct csv_record *record
 *   Receives the record, with blocks of its own. It stays as it is when the text is
 *   refused.
 * @param const char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 * @param const struct csv_format *format
 *   The delimiter and the quote, already checked.
 *
 * @return int
 *   0 on success; 1 when the text is refused, or there is no memory left.
 */
static int read_text(struct csv_record *record, const char *text, size_t length, const struct csv_format *format) {
  // The text itself is the limit.
  struct csv_parser parser;
  csv_parser_init(&parser, format, SIZE_MAX);
  if (take_whole_text(&parser, text, length) != 0) {
    csv_parser_clear(&parser);
    return 1;
  }
  // The caller's record takes over the parser's three blocks.
  *record = parser.builder.record;
  return 0;
}

/** {@inheritdoc} */
struct csv_record *csv_parse_record(const char *text, size_t length, const struct csv_format *format) {
  struct csv_format checked_format;
  if (text == NULL || csv_format_check(format, &checked_format) != 0) {
    return NULL;
  }
  struct csv_record *record = allocator_allocate(1, sizeof(struct csv_record));
  if (record == NULL) {
    return NULL;
  }
  if (read_text(record, text, length, &checked_format) != 0) {
    allocator_free(record);
    return NULL;
  }
  return record;
}
