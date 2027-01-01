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
 * @file parser.h
 * @brief Take the bytes of a CSV text one after another, and tell when a record
 *   is complete.
 *
 * The parser remembers where it is by its state alone, so its bytes can come in
 * pieces of any size.
 */

#ifndef PARSER_H
#define PARSER_H

#include <stddef.h>
#include "../include/csv_format.h"
#include "../include/csv_status_codes.h"
#include "record.h"
#include "rules.h"

/**
 * The reason when a record finds no memory.
 */
#define CSV_MEMORY_REASON "there is no memory left for the record"

/**
 * What the parser found in the bytes it took.
 */
enum csv_parser_result {

  /**
   * A part of a record: it needs more bytes.
   */
  CSV_PARSER_MORE,

  /**
   * A complete record.
   */
  CSV_PARSER_RECORD,

  /**
   * The end of the text, with no further record.
   */
  CSV_PARSER_END,

  /**
   * A refusal.
   */
  CSV_PARSER_REFUSED,
};

/**
 * The parser of one text.
 */
struct csv_parser {

  /**
   * The rules: csv_internal_machine, but for a test that changes one of them.
   *
   * @var const struct state_machine *machine.
   */
  const struct state_machine *machine;

  /**
   * The delimiter and the quote.
   *
   * @var struct csv_format format.
   */
  struct csv_format format;

  /**
   * The most bytes a record may take, the line break after it not counted. SIZE_MAX when there
   * is no limit.
   *
   * @var size_t max_record_size.
   */
  size_t max_record_size;

  /**
   * The bytes that this record has taken so far, counted in the same way.
   *
   * @var size_t record_size.
   */
  size_t record_size;

  /**
   * Where in the record the parser is.
   *
   * @var enum csv_parser_state state.
   */
  enum csv_parser_state state;

  /**
   * The line that the next byte is on, from 1.
   *
   * @var size_t line_number.
   */
  size_t line_number;

  /**
   * The line that the last opening quote is on.
   *
   * @var size_t quote_line_number.
   */
  size_t quote_line_number;

  /**
   * Why the text is refused, and on which line. Without a refusal, its status is CSV_OK.
   *
   * @var struct csv_error error.
   */
  struct csv_error error;

  /**
   * The record.
   *
   * @var struct csv_record_builder builder.
   */
  struct csv_record_builder builder;
};

/**
 * Prepare a parser for the start of a text.
 *
 * @param struct csv_parser *parser
 *   The parser.
 * @param const struct csv_format *format
 *   The delimiter and the quote, already checked.
 * @param size_t max_record_size
 *   The most bytes a record may take, the line break after it not counted. 0 is no limit.
 */
void csv_internal_parser_init(struct csv_parser *parser, const struct csv_format *format, size_t max_record_size);

/**
 * Start the next record, and forget the last one.
 *
 * @param struct csv_parser *parser
 *   The parser.
 */
void csv_internal_parser_start_record(struct csv_parser *parser);

/**
 * Take bytes until a record is complete, a byte is refused, or none is left.
 *
 * @param struct csv_parser *parser
 *   The parser.
 * @param const char *bytes
 *   The bytes.
 * @param size_t length
 *   The number of bytes.
 * @param size_t *used_length
 *   Receives how many were taken, the last one included.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_RECORD, CSV_PARSER_REFUSED, or CSV_PARSER_MORE when every byte
 *   was taken.
 */
enum csv_parser_result csv_internal_parser_take(struct csv_parser *parser, const char *bytes, size_t length, size_t *used_length);

/**
 * Tell the parser that the text ends here.
 *
 * @param struct csv_parser *parser
 *   The parser.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_RECORD for a last line without a line break, CSV_PARSER_END when
 *   no record was started, or CSV_PARSER_REFUSED.
 */
enum csv_parser_result csv_internal_parser_finish(struct csv_parser *parser);

/**
 * Refuse the text.
 *
 * @param struct csv_parser *parser
 *   The parser.
 * @param enum csv_status status
 *   The kind of the refusal.
 * @param size_t line_number
 *   The line that it is about.
 * @param const char *reason
 *   The reason, without the line.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_REFUSED.
 */
enum csv_parser_result csv_internal_parser_refuse(struct csv_parser *parser, enum csv_status status, size_t line_number, const char *reason);

/**
 * Free the record of a parser, but not the parser. Why the text is refused stays in its error.
 *
 * @param struct csv_parser *parser
 *   The parser.
 */
void csv_internal_parser_clear(struct csv_parser *parser);

#endif // PARSER_H
