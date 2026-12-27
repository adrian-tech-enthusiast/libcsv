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

#include <state_machine.h>
#include "record.h"

/**
 * Where in a record the parser is.
 */
enum csv_parser_state {

  /**
   * Before the first byte of a record.
   */
  CSV_STATE_RECORD_START,

  /**
   * After a delimiter, before the first byte of the next cell.
   */
  CSV_STATE_CELL_START,

  /**
   * In a cell without quotes.
   */
  CSV_STATE_PLAIN,

  /**
   * Between the quotes of a cell.
   */
  CSV_STATE_QUOTED,

  /**
   * After a quote in a quoted cell: it ends the cell, unless another follows.
   */
  CSV_STATE_QUOTE_SEEN,

  /**
   * After a CR that ended the last cell: only an LF can follow.
   */
  CSV_STATE_LINE_END,

  /**
   * The number of states.
   */
  CSV_STATE_COUNT
};

/**
 * What a byte means outside a quoted cell.
 */
enum csv_byte_kind {

  /**
   * The delimiter.
   */
  CSV_KIND_DELIMITER,

  /**
   * The quote.
   */
  CSV_KIND_QUOTE,

  /**
   * A CR.
   */
  CSV_KIND_CARRIAGE_RETURN,

  /**
   * An LF.
   */
  CSV_KIND_LINE_FEED,

  /**
   * Any other byte.
   */
  CSV_KIND_TEXT,

  /**
   * The number of kinds.
   */
  CSV_KIND_COUNT
};

/**
 * What the parser does with a byte that it takes. The first action is 1, because 0 is
 * STATE_MACHINE_REFUSED.
 */
enum csv_byte_action {

  /**
   * Add it to the cell.
   */
  CSV_ACTION_ADD = 1,

  /**
   * End the cell. The byte is in none.
   */
  CSV_ACTION_END_CELL,

  /**
   * Remember the line of an opening quote.
   */
  CSV_ACTION_OPEN_QUOTE,

  /**
   * Nothing but go to the next state.
   */
  CSV_ACTION_SKIP
};

/**
 * Why a text is refused.
 */
enum csv_refusal {

  /**
   * It isn't.
   */
  CSV_REFUSAL_NONE,

  /**
   * It holds a zero byte.
   */
  CSV_REFUSAL_ZERO_BYTE,

  /**
   * It ends inside a quoted cell.
   */
  CSV_REFUSAL_OPEN_QUOTE,

  /**
   * After a closing quote comes neither a delimiter nor the end of the line.
   */
  CSV_REFUSAL_TEXT_AFTER_QUOTE,

  /**
   * A CR outside quotes has no LF after it.
   */
  CSV_REFUSAL_LONE_CR,

  /**
   * A record is larger than the limit.
   */
  CSV_REFUSAL_TOO_LARGE,

  /**
   * There is no memory left for a record.
   */
  CSV_REFUSAL_NO_MEMORY,

  /**
   * It goes on after its one record.
   */
  CSV_REFUSAL_SECOND_RECORD,

  /**
   * The file that the text comes from can't be read.
   */
  CSV_REFUSAL_READ_ERROR
};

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
  CSV_PARSER_REFUSED
};

/**
 * The parser's rules as a state machine: its events are the kinds of a byte, and its
 * actions are what the parser does with one.
 */
extern const struct state_machine csv_machine;

/**
 * The parser of one text.
 */
struct csv_parser {

  /**
   * The rules: csv_machine, but for a test that changes one of them.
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
   * The most bytes a record may take, the line break after it not counted.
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
   * Why the text is refused.
   *
   * @var enum csv_refusal refusal.
   */
  enum csv_refusal refusal;

  /**
   * The line that the refusal is about.
   *
   * @var size_t refusal_line_number.
   */
  size_t refusal_line_number;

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
 *   The most bytes a record may take, the line break after it not counted.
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
 * @param enum csv_refusal refusal
 *   Why.
 * @param size_t line_number
 *   The line that the refusal is about.
 *
 * @return enum csv_parser_result
 *   CSV_PARSER_REFUSED.
 */
enum csv_parser_result csv_internal_parser_refuse(struct csv_parser *parser, enum csv_refusal refusal, size_t line_number);

/**
 * Say why a text is refused.
 *
 * @param enum csv_refusal refusal
 *   The refusal.
 *
 * @return const char*
 *   The reason, without the line and without the limit of a record; for a number
 *   that is no refusal, "it is refused".
 */
const char* csv_internal_refusal_describe(enum csv_refusal refusal);

/**
 * Write the reason of a refusal with its line, such as "line 3: it holds a zero byte".
 *
 * @param const struct csv_parser *parser
 *   The parser, which has refused its text.
 * @param char reason[CSV_REASON_SIZE]
 *   Receives the reason.
 */
void csv_internal_parser_write_reason(const struct csv_parser *parser, char reason[CSV_REASON_SIZE]);

/**
 * Free the record of a parser, but not the parser. Why the text is refused stays, so
 * csv_internal_parser_write_reason() can still tell it.
 *
 * @param struct csv_parser *parser
 *   The parser.
 */
void csv_internal_parser_clear(struct csv_parser *parser);

#endif // PARSER_H
