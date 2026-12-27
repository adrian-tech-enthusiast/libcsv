/**
 * @file parser.c
 * @brief The rules of CSV as a table, and the steps that a byte goes through.
 */
#include "parser.h"

/**
 * The quoting rules of CSV: what each kind of byte does in each state. The next
 * state CSV_STATE_RECORD_START means that the record is complete.
 *
 * The numbers are the rules of RFC 4180, section 2. A record ends at a CRLF (1), or
 * at an LF alone, which the RFC doesn't have. Delimiters stand between the cells (4).
 * A quote opens a cell only at its start (5). Behind it, delimiters and line breaks
 * are text (6), and two quotes are one (7). A quote later in a cell without quotes is
 * text, where rule 5 allows none.
 */
static const struct state_machine_transition transitions[CSV_STATE_COUNT][CSV_KIND_COUNT] = {
  [CSV_STATE_RECORD_START] = {
    [CSV_KIND_DELIMITER] = {CSV_ACTION_END_CELL, CSV_STATE_CELL_START},
    [CSV_KIND_QUOTE] = {CSV_ACTION_OPEN_QUOTE, CSV_STATE_QUOTED},
    [CSV_KIND_CARRIAGE_RETURN] = {CSV_ACTION_SKIP, CSV_STATE_LINE_END},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_SKIP, CSV_STATE_RECORD_START},
    [CSV_KIND_TEXT] = {CSV_ACTION_ADD, CSV_STATE_PLAIN},
  },
  [CSV_STATE_CELL_START] = {
    [CSV_KIND_DELIMITER] = {CSV_ACTION_END_CELL, CSV_STATE_CELL_START},
    [CSV_KIND_QUOTE] = {CSV_ACTION_OPEN_QUOTE, CSV_STATE_QUOTED},
    [CSV_KIND_CARRIAGE_RETURN] = {CSV_ACTION_END_CELL, CSV_STATE_LINE_END},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_END_CELL, CSV_STATE_RECORD_START},
    [CSV_KIND_TEXT] = {CSV_ACTION_ADD, CSV_STATE_PLAIN},
  },
  [CSV_STATE_PLAIN] = {
    [CSV_KIND_DELIMITER] = {CSV_ACTION_END_CELL, CSV_STATE_CELL_START},
    [CSV_KIND_QUOTE] = {CSV_ACTION_ADD, CSV_STATE_PLAIN},
    [CSV_KIND_CARRIAGE_RETURN] = {CSV_ACTION_END_CELL, CSV_STATE_LINE_END},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_END_CELL, CSV_STATE_RECORD_START},
    [CSV_KIND_TEXT] = {CSV_ACTION_ADD, CSV_STATE_PLAIN},
  },
  [CSV_STATE_QUOTED] = {
    [CSV_KIND_DELIMITER] = {CSV_ACTION_ADD, CSV_STATE_QUOTED},
    [CSV_KIND_QUOTE] = {CSV_ACTION_SKIP, CSV_STATE_QUOTE_SEEN},
    [CSV_KIND_CARRIAGE_RETURN] = {CSV_ACTION_ADD, CSV_STATE_QUOTED},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_ADD, CSV_STATE_QUOTED},
    [CSV_KIND_TEXT] = {CSV_ACTION_ADD, CSV_STATE_QUOTED},
  },
  [CSV_STATE_QUOTE_SEEN] = {
    [CSV_KIND_DELIMITER] = {CSV_ACTION_END_CELL, CSV_STATE_CELL_START},
    [CSV_KIND_QUOTE] = {CSV_ACTION_ADD, CSV_STATE_QUOTED},
    [CSV_KIND_CARRIAGE_RETURN] = {CSV_ACTION_END_CELL, CSV_STATE_LINE_END},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_END_CELL, CSV_STATE_RECORD_START},
    [CSV_KIND_TEXT] = {STATE_MACHINE_REFUSED, 0},
  },
  [CSV_STATE_LINE_END] = {
    [CSV_KIND_DELIMITER] = {STATE_MACHINE_REFUSED, 0},
    [CSV_KIND_QUOTE] = {STATE_MACHINE_REFUSED, 0},
    [CSV_KIND_CARRIAGE_RETURN] = {STATE_MACHINE_REFUSED, 0},
    [CSV_KIND_LINE_FEED] = {CSV_ACTION_SKIP, CSV_STATE_RECORD_START},
    [CSV_KIND_TEXT] = {STATE_MACHINE_REFUSED, 0},
  },
};

/**
 * The states in which a text may end: all of them but one. A quoted cell needs its
 * closing quote.
 *
 * This list is for state_machine_check(). csv_internal_parser_finish() has the same rule as one
 * comparison, because it also names the line of the quote. A test keeps both together.
 */
static const int end_states[] = {CSV_STATE_RECORD_START, CSV_STATE_CELL_START, CSV_STATE_PLAIN, CSV_STATE_QUOTE_SEEN, CSV_STATE_LINE_END};

/** {@inheritdoc} */
const struct state_machine csv_machine = {
  .table = &transitions,
  .state_count = CSV_STATE_COUNT,
  .event_count = CSV_KIND_COUNT,
  .last_action = CSV_ACTION_SKIP,
  .end_states = end_states,
  .end_count = (int)(sizeof(end_states) / sizeof(end_states[0])),
};

/**
 * Tell what a byte means outside a quoted cell.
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
  if (action == CSV_ACTION_END_CELL) {
    return csv_internal_record_builder_end_cell(&parser->builder);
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
 * End the last cell of a text.
 *
 * @param struct csv_parser *parser
 *   The parser, inside a record.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
static int end_last_cell(struct csv_parser *parser) {
  // A CR has ended it already.
  if (parser->state == CSV_STATE_LINE_END) {
    return 0;
  }
  return csv_internal_record_builder_end_cell(&parser->builder);
}

/** {@inheritdoc} */
void csv_internal_parser_init(struct csv_parser *parser, const struct csv_format *format, size_t max_record_size) {
  parser->machine = &csv_machine;
  parser->format = *format;
  parser->max_record_size = max_record_size;
  parser->line_number = 1;
  parser->quote_line_number = 0;
  parser->refusal = CSV_REFUSAL_NONE;
  parser->refusal_line_number = 0;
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
  if (end_last_cell(parser) != 0) {
    return csv_internal_parser_refuse(parser, CSV_REFUSAL_NO_MEMORY, parser->line_number);
  }
  csv_internal_record_builder_finish(&parser->builder);
  return CSV_PARSER_RECORD;
}

/** {@inheritdoc} */
enum csv_parser_result csv_internal_parser_refuse(struct csv_parser *parser, enum csv_refusal refusal, size_t line_number) {
  parser->refusal = refusal;
  parser->refusal_line_number = line_number;
  return CSV_PARSER_REFUSED;
}

/** {@inheritdoc} */
const char* csv_internal_refusal_describe(enum csv_refusal refusal) {
  switch (refusal) {
    case CSV_REFUSAL_NONE:
      return "it isn't refused";
    case CSV_REFUSAL_ZERO_BYTE:
      return "it holds a zero byte";
    case CSV_REFUSAL_OPEN_QUOTE:
      return "the quote that opens here never closes";
    case CSV_REFUSAL_TEXT_AFTER_QUOTE:
      return "there is text after a closing quote";
    case CSV_REFUSAL_LONE_CR:
      return "a CR has no LF after it";
    case CSV_REFUSAL_TOO_LARGE:
      return "the record is too large";
    case CSV_REFUSAL_NO_MEMORY:
      return "there is no memory left for the record";
    case CSV_REFUSAL_SECOND_RECORD:
      return "there is text after the record";
    case CSV_REFUSAL_READ_ERROR:
      return "the file can't be read";
    default:
      return "it is refused";
  }
}

/** {@inheritdoc} */
void csv_internal_parser_write_reason(const struct csv_parser *parser, char reason[CSV_REASON_SIZE]) {
  if (parser->refusal == CSV_REFUSAL_TOO_LARGE) {
    (void)snprintf(reason, CSV_REASON_SIZE, "line %zu: the record that starts here is larger than %zu bytes", parser->refusal_line_number, parser->max_record_size);
    return;
  }
  const char *description = csv_internal_refusal_describe(parser->refusal);
  (void)snprintf(reason, CSV_REASON_SIZE, "line %zu: %s", parser->refusal_line_number, description);
}

/** {@inheritdoc} */
void csv_internal_parser_clear(struct csv_parser *parser) {
  csv_internal_record_builder_clear(&parser->builder);
}
