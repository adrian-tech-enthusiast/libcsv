#include "parser.h"

/**
 * What a byte means outside a quoted cell.
 */
enum byte_kind {

  /**
   * The delimiter.
   */
  KIND_DELIMITER,

  /**
   * The quote.
   */
  KIND_QUOTE,

  /**
   * A CR.
   */
  KIND_CARRIAGE_RETURN,

  /**
   * An LF.
   */
  KIND_LINE_FEED,

  /**
   * Any other byte.
   */
  KIND_TEXT,

  /**
   * The number of kinds.
   */
  KIND_COUNT
};

/**
 * What the parser does with a byte.
 */
enum byte_action {

  /**
   * Add it to the cell.
   */
  ACTION_ADD,

  /**
   * End the cell. The byte is in none.
   */
  ACTION_END_CELL,

  /**
   * Remember the line of an opening quote.
   */
  ACTION_OPEN_QUOTE,

  /**
   * Nothing but go to the next state.
   */
  ACTION_SKIP,

  /**
   * Refuse the text.
   */
  ACTION_REFUSE
};

/**
 * One step of the parser.
 */
struct transition {

  /**
   * What to do with the byte.
   *
   * @var enum byte_action action.
   */
  enum byte_action action;

  /**
   * The state after it. CSV_STATE_RECORD_START means that the record is
   * complete.
   *
   * @var enum csv_parser_state next_state.
   */
  enum csv_parser_state next_state;
};

/**
 * The quoting rules of CSV: what each kind of byte does in each state.
 *
 * The numbers are the rules of RFC 4180, section 2. A record ends at a CRLF (1), or
 * at an LF alone, which the RFC doesn't have. Delimiters stand between the cells (4).
 * A quote opens a cell only at its start (5). Behind it, delimiters and line breaks
 * are text (6), and two quotes are one (7). A quote later in a cell without quotes is
 * text, where rule 5 allows none.
 */
static const struct transition transitions[CSV_STATE_COUNT][KIND_COUNT] = {
  [CSV_STATE_RECORD_START] = {
    [KIND_DELIMITER] = {ACTION_END_CELL, CSV_STATE_CELL_START},
    [KIND_QUOTE] = {ACTION_OPEN_QUOTE, CSV_STATE_QUOTED},
    [KIND_CARRIAGE_RETURN] = {ACTION_SKIP, CSV_STATE_LINE_END},
    [KIND_LINE_FEED] = {ACTION_SKIP, CSV_STATE_RECORD_START},
    [KIND_TEXT] = {ACTION_ADD, CSV_STATE_PLAIN},
  },
  [CSV_STATE_CELL_START] = {
    [KIND_DELIMITER] = {ACTION_END_CELL, CSV_STATE_CELL_START},
    [KIND_QUOTE] = {ACTION_OPEN_QUOTE, CSV_STATE_QUOTED},
    [KIND_CARRIAGE_RETURN] = {ACTION_END_CELL, CSV_STATE_LINE_END},
    [KIND_LINE_FEED] = {ACTION_END_CELL, CSV_STATE_RECORD_START},
    [KIND_TEXT] = {ACTION_ADD, CSV_STATE_PLAIN},
  },
  [CSV_STATE_PLAIN] = {
    [KIND_DELIMITER] = {ACTION_END_CELL, CSV_STATE_CELL_START},
    [KIND_QUOTE] = {ACTION_ADD, CSV_STATE_PLAIN},
    [KIND_CARRIAGE_RETURN] = {ACTION_END_CELL, CSV_STATE_LINE_END},
    [KIND_LINE_FEED] = {ACTION_END_CELL, CSV_STATE_RECORD_START},
    [KIND_TEXT] = {ACTION_ADD, CSV_STATE_PLAIN},
  },
  [CSV_STATE_QUOTED] = {
    [KIND_DELIMITER] = {ACTION_ADD, CSV_STATE_QUOTED},
    [KIND_QUOTE] = {ACTION_SKIP, CSV_STATE_QUOTE_SEEN},
    [KIND_CARRIAGE_RETURN] = {ACTION_ADD, CSV_STATE_QUOTED},
    [KIND_LINE_FEED] = {ACTION_ADD, CSV_STATE_QUOTED},
    [KIND_TEXT] = {ACTION_ADD, CSV_STATE_QUOTED},
  },
  [CSV_STATE_QUOTE_SEEN] = {
    [KIND_DELIMITER] = {ACTION_END_CELL, CSV_STATE_CELL_START},
    [KIND_QUOTE] = {ACTION_ADD, CSV_STATE_QUOTED},
    [KIND_CARRIAGE_RETURN] = {ACTION_END_CELL, CSV_STATE_LINE_END},
    [KIND_LINE_FEED] = {ACTION_END_CELL, CSV_STATE_RECORD_START},
    [KIND_TEXT] = {ACTION_REFUSE, CSV_STATE_QUOTE_SEEN},
  },
  [CSV_STATE_LINE_END] = {
    [KIND_DELIMITER] = {ACTION_REFUSE, CSV_STATE_LINE_END},
    [KIND_QUOTE] = {ACTION_REFUSE, CSV_STATE_LINE_END},
    [KIND_CARRIAGE_RETURN] = {ACTION_REFUSE, CSV_STATE_LINE_END},
    [KIND_LINE_FEED] = {ACTION_SKIP, CSV_STATE_RECORD_START},
    [KIND_TEXT] = {ACTION_REFUSE, CSV_STATE_LINE_END},
  },
};

/**
 * Tell what a byte means outside a quoted cell.
 *
 * @param char byte
 *   The byte.
 * @param const struct csv_format *format
 *   The delimiter and the quote.
 *
 * @return enum byte_kind
 *   Its kind.
 */
static enum byte_kind find_kind(char byte, const struct csv_format *format) {
  if (byte == format->delimiter) {
    return KIND_DELIMITER;
  }
  if (byte == format->quote) {
    return KIND_QUOTE;
  }
  if (byte == '\r') {
    return KIND_CARRIAGE_RETURN;
  }
  if (byte == '\n') {
    return KIND_LINE_FEED;
  }
  return KIND_TEXT;
}

/**
 * Do what a step says with its byte.
 *
 * @param struct csv_parser *parser
 *   The parser.
 * @param enum byte_action action
 *   What to do; not ACTION_REFUSE.
 * @param char byte
 *   The byte.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
static int apply_action(struct csv_parser *parser, enum byte_action action, char byte) {
  if (action == ACTION_ADD) {
    return csv_record_builder_add_byte(&parser->builder, byte);
  }
  if (action == ACTION_END_CELL) {
    return csv_record_builder_end_cell(&parser->builder);
  }
  if (action == ACTION_OPEN_QUOTE) {
    parser->quote_line_number = parser->line_number;
  }
  return 0;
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
    return csv_parser_refuse(parser, CSV_REFUSAL_ZERO_BYTE, parser->line_number);
  }
  enum byte_kind kind = find_kind(byte, &parser->format);
  const struct transition *transition = &transitions[parser->state][kind];
  if (transition->action == ACTION_REFUSE) {
    enum csv_refusal refusal = (parser->state == CSV_STATE_LINE_END) ? CSV_REFUSAL_LONE_CR : CSV_REFUSAL_TEXT_AFTER_QUOTE;
    return csv_parser_refuse(parser, refusal, parser->line_number);
  }

  // The line break after a record isn't a part of it.
  enum csv_parser_state next_state = transition->next_state;
  int is_line_break = (next_state == CSV_STATE_LINE_END) || (next_state == CSV_STATE_RECORD_START);
  if (is_line_break == 0) {
    if (parser->record_size == parser->max_record_size) {
      return csv_parser_refuse(parser, CSV_REFUSAL_TOO_LARGE, parser->builder.record.line_number);
    }
    parser->record_size++;
  }

  if (apply_action(parser, transition->action, byte) != 0) {
    return csv_parser_refuse(parser, CSV_REFUSAL_NO_MEMORY, parser->line_number);
  }
  if (byte == '\n') {
    parser->line_number++;
  }
  parser->state = next_state;
  if (next_state == CSV_STATE_RECORD_START) {
    csv_record_builder_finish(&parser->builder);
    return CSV_PARSER_RECORD;
  }
  return CSV_PARSER_MORE;
}

/** {@inheritdoc} */
void csv_parser_init(struct csv_parser *parser, const struct csv_format *format, size_t max_record_size) {
  parser->format = *format;
  parser->max_record_size = max_record_size;
  parser->line_number = 1;
  parser->quote_line_number = 0;
  parser->refusal = CSV_REFUSAL_NONE;
  parser->refusal_line_number = 0;
  csv_record_builder_init(&parser->builder);
  csv_parser_start_record(parser);
}

/** {@inheritdoc} */
void csv_parser_start_record(struct csv_parser *parser) {
  parser->record_size = 0;
  parser->state = CSV_STATE_RECORD_START;
  csv_record_builder_start(&parser->builder, parser->line_number);
}

/** {@inheritdoc} */
enum csv_parser_result csv_parser_take(struct csv_parser *parser, const char *bytes, size_t length, size_t *used_length) {
  enum csv_parser_result result = CSV_PARSER_MORE;
  size_t position = 0;
  while ((position < length) && (result == CSV_PARSER_MORE)) {
    result = take_byte(parser, bytes[position]);
    position++;
  }
  *used_length = position;
  return result;
}

/** {@inheritdoc} */
enum csv_parser_result csv_parser_finish(struct csv_parser *parser) {
  if (parser->state == CSV_STATE_RECORD_START) {
    return CSV_PARSER_END;
  }
  if (parser->state == CSV_STATE_QUOTED) {
    return csv_parser_refuse(parser, CSV_REFUSAL_OPEN_QUOTE, parser->quote_line_number);
  }
  // The last record needs no line break (RFC 4180, section 2, rule 2). After a CR,
  // its last cell has ended already.
  if (parser->state != CSV_STATE_LINE_END) {
    int cell_status = csv_record_builder_end_cell(&parser->builder);
    if (cell_status != 0) {
      return csv_parser_refuse(parser, CSV_REFUSAL_NO_MEMORY, parser->line_number);
    }
  }
  csv_record_builder_finish(&parser->builder);
  return CSV_PARSER_RECORD;
}

/** {@inheritdoc} */
enum csv_parser_result csv_parser_refuse(struct csv_parser *parser, enum csv_refusal refusal, size_t line_number) {
  parser->refusal = refusal;
  parser->refusal_line_number = line_number;
  return CSV_PARSER_REFUSED;
}

/** {@inheritdoc} */
const char *csv_refusal_describe(enum csv_refusal refusal) {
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
    case CSV_REFUSAL_READ_ERROR:
      return "the file can't be read";
    default:
      return "it is refused";
  }
}

/** {@inheritdoc} */
void csv_parser_clear(struct csv_parser *parser) {
  csv_record_builder_clear(&parser->builder);
}
