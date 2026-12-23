#include <stdint.h>
#include <allocator.h>
#include "format.h"
#include "parser.h"

/**
 * Give a text to a parser, and tell whether it holds one record.
 *
 * @param struct csv_parser *parser
 *   The parser, at the start of the text. It holds the record afterwards.
 * @param const char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 *
 * @return int
 *   0 when it does; 1 when the text is refused, or holds more than one record.
 */
static int parse_whole_text(struct csv_parser *parser, const char *text, size_t length) {
  size_t mark_length = csv_format_mark_length(text, length);
  size_t record_length = length - mark_length;
  size_t used_length = 0;
  enum csv_parser_result result = csv_parser_take(parser, text + mark_length, record_length, &used_length);
  if (result == CSV_PARSER_MORE) {
    result = csv_parser_finish(parser);
  }
  if (result == CSV_PARSER_REFUSED) {
    return 1;
  }
  // CSV_PARSER_END is an empty text: a record with no cells.
  return (used_length < record_length);
}

/** {@inheritdoc} */
struct csv_record *csv_parse_record(const char *text, size_t length, const struct csv_format *format) {
  if (text == NULL) {
    return NULL;
  }
  struct csv_format checked_format;
  int format_status = csv_format_check(format, &checked_format);
  if (format_status != 0) {
    return NULL;
  }
  struct csv_record *record = allocator_allocate(1, sizeof(struct csv_record));
  if (record == NULL) {
    return NULL;
  }
  // The text itself is the limit.
  struct csv_parser parser;
  csv_parser_init(&parser, &checked_format, SIZE_MAX);
  if (parse_whole_text(&parser, text, length) != 0) {
    csv_parser_clear(&parser);
    allocator_free(record);
    return NULL;
  }
  // The caller's record takes over the parser's three blocks.
  *record = parser.builder.record;
  return record;
}
