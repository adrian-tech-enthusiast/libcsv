/**
 * @file parse_record.c
 * @brief Read the one record of a text that is in memory.
 */
#include <stdint.h>
#include <allocator.h>
#include "format.h"
#include "parser.h"

/**
 * Prepare a parser for the text of a caller.
 *
 * @param struct csv_parser *parser
 *   The parser.
 * @param const char *text
 *   The text.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 *
 * @return const char*
 *   What is wrong with the text or the format; NULL when the parser can start.
 */
static const char* prepare_parser(struct csv_parser *parser, const char *text, const struct csv_format *format) {
  if (text == NULL) {
    return "the text is NULL";
  }
  struct csv_format checked_format;
  if (csv_internal_format_check(format, &checked_format) != 0) {
    return CSV_FORMAT_REASON;
  }
  // The text itself is the limit.
  csv_internal_parser_init(parser, &checked_format, SIZE_MAX);
  return NULL;
}

/**
 * Give a text to a parser, which has to find one record in it.
 *
 * @param struct csv_parser *parser
 *   The parser, at the start of the text. It holds the record afterwards, or why the
 *   text is refused.
 * @param const char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_RECORD, CSV_PARSER_END for an empty text, or CSV_PARSER_REFUSED.
 */
static enum csv_parser_result take_whole_text(struct csv_parser *parser, const char *text, size_t length) {
  size_t mark_length = csv_internal_format_mark_length(text, length);
  size_t record_length = length - mark_length;
  size_t used_length = 0;
  enum csv_parser_result result = csv_internal_parser_take(parser, text + mark_length, record_length, &used_length);
  if (result == CSV_PARSER_MORE) {
    return csv_internal_parser_finish(parser);
  }
  if (result == CSV_PARSER_RECORD && used_length < record_length) {
    return csv_internal_parser_refuse(parser, CSV_REFUSAL_SECOND_RECORD, parser->line_number);
  }
  return result;
}

/**
 * Read the record of a text.
 *
 * @param struct csv_record *record
 *   Receives the record. It stays as it is when the text is refused.
 * @param struct csv_parser *parser
 *   The parser, at the start of the text. It still knows afterwards why the text is
 *   refused, also when its record is freed here.
 * @param const char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 *
 * @return int
 *   0 on success; 1 when the text is refused, or there is no memory left.
 */
static int fill_record(struct csv_record *record, struct csv_parser *parser, const char *text, size_t length) {
  if (take_whole_text(parser, text, length) == CSV_PARSER_REFUSED) {
    csv_internal_parser_clear(parser);
    return 1;
  }
  // The caller's record takes over the parser's three blocks.
  *record = parser->builder.record;
  return 0;
}

/**
 * Refuse a text with a finished reason.
 *
 * @param char reason[CSV_REASON_SIZE]
 *   Receives the reason.
 * @param const char *message
 *   The reason.
 *
 * @return struct csv_record*
 *   NULL always.
 */
static struct csv_record* refuse_text(char reason[CSV_REASON_SIZE], const char *message) {
  (void)snprintf(reason, CSV_REASON_SIZE, "%s", message);
  return NULL;
}

/** {@inheritdoc} */
struct csv_record* csv_parse_record(const char *text, size_t length, const struct csv_format *format, char reason[CSV_REASON_SIZE]) {
  if (reason == NULL) {
    return NULL;
  }
  struct csv_parser parser;
  const char *wrong_argument = prepare_parser(&parser, text, format);
  if (wrong_argument != NULL) {
    return refuse_text(reason, wrong_argument);
  }
  struct csv_record *record = allocator_allocate(1, sizeof(struct csv_record));
  if (record == NULL) {
    return refuse_text(reason, "there is no memory left");
  }
  if (fill_record(record, &parser, text, length) != 0) {
    csv_internal_parser_write_reason(&parser, reason);
    allocator_free(record);
    return NULL;
  }
  reason[0] = '\0';
  return record;
}
