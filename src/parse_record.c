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
 * @file parse_record.c
 * @brief Read the one record of a text that is in memory.
 */

#include <allocator.h>
#include <strutils.h>
#include "format.h"
#include "parser.h"
#include "record.h"
#include "refusal.h"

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

  // It needs no limit: the text is in memory already.
  csv_internal_parser_init(parser, &checked_format, 0);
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
  if (csv_internal_record_builder_reserve(&parser->builder, length) != 0) {
    return csv_internal_parser_refuse(parser, CSV_REFUSAL_NO_MEMORY, parser->line_number);
  }
  size_t mark_length = st_byte_order_mark_length(text, length);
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

/** {@inheritdoc} */
struct csv_record* csv_parse_record(const char *text, size_t length, const struct csv_format *format, char reason[CSV_REASON_SIZE]) {
  if (reason == NULL) {
    return NULL;
  }
  struct csv_parser parser;
  const char *wrong_argument = prepare_parser(&parser, text, format);
  if (wrong_argument != NULL) {
    csv_internal_refusal_copy(wrong_argument, reason);
    return NULL;
  }
  struct csv_record *record = allocator_allocate(1, sizeof(struct csv_record));
  if (record == NULL) {
    csv_internal_refusal_copy("there is no memory left", reason);
    return NULL;
  }
  if (fill_record(record, &parser, text, length) != 0) {
    csv_internal_refusal_write(&parser.refusal, reason);
    allocator_free(record);
    return NULL;
  }
  reason[0] = '\0';
  return record;
}
