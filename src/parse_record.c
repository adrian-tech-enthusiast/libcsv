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
#include <utf8.h>
#include "error.h"
#include "format.h"
#include "parser.h"
#include "record.h"

/**
 * Look for an argument of csv_parse_record() that it can't work with.
 *
 * @param const char *text
 *   The text.
 * @param const struct csv_format *format
 *   The delimiter and the quote, or NULL.
 * @param struct csv_record *const *record_out
 *   Where the record goes.
 *
 * @return const char*
 *   What is wrong with the first one; NULL when all are fine.
 */
static const char* find_wrong_argument(const char *text, const struct csv_format *format, struct csv_record *const *record_out) {
  if (text == NULL) {
    return "the text is NULL";
  }
  if (record_out == NULL) {
    return "there is nowhere to put the record";
  }
  return (csv_check_format(format) == CSV_OK) ? NULL : CSV_FORMAT_REASON;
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
  if (csv_internal_record_builder_reserve(&parser->builder, length) != CSV_OK) {
    return csv_internal_parser_refuse(parser, CSV_NO_MEMORY, parser->line_number, CSV_MEMORY_REASON);
  }
  size_t mark_length = utf8_measure_byte_order_mark(text, length);
  size_t record_length = length - mark_length;
  size_t used_length = 0;
  enum csv_parser_result result = csv_internal_parser_take(parser, text + mark_length, record_length, &used_length);
  if (result == CSV_PARSER_MORE) {
    return csv_internal_parser_finish(parser);
  }
  if (result == CSV_PARSER_RECORD && used_length < record_length) {
    return csv_internal_parser_refuse(parser, CSV_WRONG_FORM, parser->line_number, "there is text after the record");
  }
  return result;
}

/**
 * Read the record of a text into a builder.
 *
 * @param struct csv_record_builder *builder
 *   Receives the record and its three blocks. It stays as it is when the text is refused.
 * @param const char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 * @param const struct csv_format *format
 *   The delimiter and the quote, already checked, or NULL.
 * @param struct csv_error *error
 *   Receives how it went. It may be NULL.
 *
 * @return enum csv_status
 *   CSV_OK, CSV_WRONG_FORM or CSV_NO_MEMORY.
 */
static enum csv_status fill_builder(struct csv_record_builder *builder, const char *text, size_t length, const struct csv_format *format, struct csv_error *error) {
  struct csv_format used_format = csv_internal_choose_format(format);

  // It needs no limit: the text is in memory already.
  struct csv_parser parser;
  csv_internal_parser_init(&parser, &used_format, CSV_NO_LIMIT);
  enum csv_parser_result result = take_whole_text(&parser, text, length);
  if (result == CSV_PARSER_REFUSED) {
    csv_internal_copy_error(error, &parser.error);
    csv_internal_parser_clear(&parser);
    return parser.error.status;
  }

  // The caller's record takes over the three blocks of the parser.
  *builder = parser.builder;
  csv_internal_clear_error(error);
  return CSV_OK;
}

/** {@inheritdoc} */
enum csv_status csv_parse_record(const char *text, size_t length, const struct csv_format *format, struct csv_record **record_out, struct csv_error *error) {
  if (record_out != NULL) {
    *record_out = NULL;
  }
  const char *wrong_argument = find_wrong_argument(text, format, record_out);
  if (wrong_argument != NULL) {
    csv_internal_set_error(error, CSV_BAD_ARGUMENT, 0, wrong_argument);
    return CSV_BAD_ARGUMENT;
  }
  struct csv_record_builder *builder = allocator_allocate(1, sizeof(*builder));
  if (builder == NULL) {
    csv_internal_set_error(error, CSV_NO_MEMORY, 0, "there is no memory left");
    return CSV_NO_MEMORY;
  }
  enum csv_status status = fill_builder(builder, text, length, format, error);
  if (status != CSV_OK) {
    allocator_free(builder);
    return status;
  }
  *record_out = (struct csv_record *)builder;
  return CSV_OK;
}
