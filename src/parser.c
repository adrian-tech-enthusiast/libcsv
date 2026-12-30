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
 * @file parser.c
 * @brief Take the bytes of a text one after another. rules.c says what a byte does, record.c
 *   keeps it, and the parser tells when a record is complete, or why there is none.
 */

#include <stdint.h>
#include <state_machine.h>
#include "parser.h"

/**
 * Tell what a byte means outside a quoted field.
 *
 * @param char byte
 *   The byte.
 * @param const struct csv_format *format
 *   The delimiter and the quote.
 *
 * @return enum csv_byte_kind
 *   Its kind.
 */
static enum csv_byte_kind find_kind(char byte, const struct csv_format *format) {
  if (byte == format->delimiter) {
    return CSV_KIND_DELIMITER;
  }
  if (byte == format->quote) {
    return CSV_KIND_QUOTE;
  }
  if (byte == '\r') {
    return CSV_KIND_CARRIAGE_RETURN;
  }
  if (byte == '\n') {
    return CSV_KIND_LINE_FEED;
  }
  return CSV_KIND_TEXT;
}

/**
 * Give what the parser does with a byte in its state.
 *
 * @param const struct csv_parser *parser
 *   The parser.
 * @param char byte
 *   The byte.
 *
 * @return const struct state_machine_transition*
 *   The action and the next state; NULL when the byte can't stand here.
 */
static const struct state_machine_transition* find_transition(const struct csv_parser *parser, char byte) {
  enum csv_byte_kind kind = find_kind(byte, &parser->format);
  return state_machine_find(parser->machine, (int)parser->state, (int)kind);
}

/**
 * Refuse a byte that can't stand here.
 *
 * @param struct csv_parser *parser
 *   The parser, in the state that has no transition for the byte.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_REFUSED.
 */
static enum csv_parser_result refuse_byte(struct csv_parser *parser) {
  if (parser->state == CSV_STATE_LINE_END) {
    return csv_internal_parser_refuse(parser, CSV_REFUSAL_LONE_CR, parser->line_number);
  }
  return csv_internal_parser_refuse(parser, CSV_REFUSAL_TEXT_AFTER_QUOTE, parser->line_number);
}

/**
 * Count a byte for the size of its record.
 *
 * @param struct csv_parser *parser
 *   The parser.
 * @param enum csv_parser_state next_state
 *   The state that the byte leads to.
 *
 * @return int
 *   0 on success; 1 when the record has as many bytes as it may take already.
 */
static int count_byte(struct csv_parser *parser, enum csv_parser_state next_state) {
  // The line break after a record isn't a part of it.
  if (next_state == CSV_STATE_LINE_END || next_state == CSV_STATE_RECORD_START) {
    return 0;
  }
  if (parser->record_size == parser->max_record_size) {
    return 1;
  }
  parser->record_size++;
  return 0;
}

/**
 * Do what a step says with its byte.
 *
 * @param struct csv_parser *parser
 *   The parser.
 * @param enum csv_byte_action action
 *   What to do.
 * @param char byte
 *   The byte.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
static int apply_action(struct csv_parser *parser, enum csv_byte_action action, char byte) {
  if (action == CSV_ACTION_ADD) {
    return csv_internal_record_builder_add_byte(&parser->builder, byte);
  }
  if (action == CSV_ACTION_END_FIELD) {
    return csv_internal_record_builder_end_field(&parser->builder);
  }
  if (action == CSV_ACTION_OPEN_QUOTE) {
    parser->quote_line_number = parser->line_number;
  }

  // CSV_ACTION_SKIP: the byte only leads to the next state.
  return 0;
}

/**
 * Go to the next state, and tell whether the record is complete there.
 *
 * @param struct csv_parser *parser
 *   The parser.
 * @param enum csv_parser_state next_state
 *   The next state.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_RECORD at the start of the next record; otherwise CSV_PARSER_MORE.
 */
static enum csv_parser_result enter_state(struct csv_parser *parser, enum csv_parser_state next_state) {
  parser->state = next_state;
  if (next_state != CSV_STATE_RECORD_START) {
    return CSV_PARSER_MORE;
  }
  csv_internal_record_builder_finish(&parser->builder);
  return CSV_PARSER_RECORD;
}

/**
 * Take one byte.
 *
 * @param struct csv_parser *parser
 *   The parser.
 * @param char byte
 *   The byte.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_MORE, CSV_PARSER_RECORD or CSV_PARSER_REFUSED.
 */
static enum csv_parser_result take_byte(struct csv_parser *parser, char byte) {
  if (byte == '\0') {
    return csv_internal_parser_refuse(parser, CSV_REFUSAL_ZERO_BYTE, parser->line_number);
  }
  const struct state_machine_transition *transition = find_transition(parser, byte);
  if (transition == NULL) {
    return refuse_byte(parser);
  }
  enum csv_parser_state next_state = (enum csv_parser_state)transition->next_state;
  if (count_byte(parser, next_state) != 0) {
    return csv_internal_parser_refuse(parser, CSV_REFUSAL_TOO_LARGE, parser->builder.record.line_number);
  }
  if (apply_action(parser, (enum csv_byte_action)transition->action, byte) != 0) {
    return csv_internal_parser_refuse(parser, CSV_REFUSAL_NO_MEMORY, parser->line_number);
  }
  if (byte == '\n') {
    parser->line_number++;
  }
  return enter_state(parser, next_state);
}

/**
 * End the last field of a text.
 *
 * @param struct csv_parser *parser
 *   The parser, inside a record.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
static int end_last_field(struct csv_parser *parser) {
  // A CR has ended it already.
  if (parser->state == CSV_STATE_LINE_END) {
    return 0;
  }
  return csv_internal_record_builder_end_field(&parser->builder);
}

/** {@inheritdoc} */
void csv_internal_parser_init(struct csv_parser *parser, const struct csv_format *format, size_t max_record_size) {
  parser->machine = &csv_internal_machine;
  parser->format = *format;
  parser->max_record_size = (max_record_size == 0) ? SIZE_MAX : max_record_size;
  parser->line_number = 1;
  parser->quote_line_number = 0;
  parser->refusal = (struct csv_refusal){.kind = CSV_REFUSAL_NONE, .max_record_size = parser->max_record_size};
  csv_internal_record_builder_init(&parser->builder);
  csv_internal_parser_start_record(parser);
}

/** {@inheritdoc} */
void csv_internal_parser_start_record(struct csv_parser *parser) {
  parser->record_size = 0;
  parser->state = CSV_STATE_RECORD_START;
  csv_internal_record_builder_start(&parser->builder, parser->line_number);
}

/** {@inheritdoc} */
enum csv_parser_result csv_internal_parser_take(struct csv_parser *parser, const char *bytes, size_t length, size_t *used_length) {
  enum csv_parser_result result = CSV_PARSER_MORE;
  size_t position = 0;
  while (position < length && result == CSV_PARSER_MORE) {
    result = take_byte(parser, bytes[position]);
    position++;
  }
  *used_length = position;
  return result;
}

/** {@inheritdoc} */
enum csv_parser_result csv_internal_parser_finish(struct csv_parser *parser) {
  if (parser->state == CSV_STATE_RECORD_START) {
    return CSV_PARSER_END;
  }
  if (parser->state == CSV_STATE_QUOTED) {
    return csv_internal_parser_refuse(parser, CSV_REFUSAL_OPEN_QUOTE, parser->quote_line_number);
  }

  // The last record needs no line break (RFC 4180, section 2, rule 2).
  if (end_last_field(parser) != 0) {
    return csv_internal_parser_refuse(parser, CSV_REFUSAL_NO_MEMORY, parser->line_number);
  }
  csv_internal_record_builder_finish(&parser->builder);
  return CSV_PARSER_RECORD;
}

/** {@inheritdoc} */
enum csv_parser_result csv_internal_parser_refuse(struct csv_parser *parser, enum csv_refusal_kind kind, size_t line_number) {
  parser->refusal.kind = kind;
  parser->refusal.line_number = line_number;
  return CSV_PARSER_REFUSED;
}

/** {@inheritdoc} */
void csv_internal_parser_clear(struct csv_parser *parser) {
  csv_internal_record_builder_clear(&parser->builder);
}
